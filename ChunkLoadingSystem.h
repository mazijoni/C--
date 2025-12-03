#ifndef CHUNK_LOADING_SYSTEM_H
#define CHUNK_LOADING_SYSTEM_H

#include "World.h"
#include "WorldGenerator.h"
#include "MeshBuilder.h"
#include <vector>
#include <queue>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <atomic>
#include <algorithm>
#include <cmath>

// Forward declarations
struct ChunkMeshData;
struct ChunkJob;

// Job types for the pipeline
enum class JobType {
    GENERATE_BLOCKS,  // Step 1: Generate terrain data
    BUILD_MESH        // Step 2: Build mesh from blocks
};

// Job for worker threads
struct ChunkJob {
    JobType type;
    int chunkX;
    int chunkZ;
    Chunk* chunk;           // For GENERATE_BLOCKS
    ChunkMeshData* meshData; // For BUILD_MESH
    int distanceSquared;    // For priority sorting
    
    ChunkJob(JobType t, int x, int z, int distSq) 
        : type(t), chunkX(x), chunkZ(z), chunk(nullptr), meshData(nullptr), distanceSquared(distSq) {}
    
    // Priority: closer chunks first
    bool operator<(const ChunkJob& other) const {
        return distanceSquared > other.distanceSquared; // Greater = lower priority in std::priority_queue
    }
};

// Mesh data ready to upload to GPU
struct ChunkMeshData {
    int chunkX;
    int chunkZ;
    std::vector<Vertex> vertices;
    std::vector<unsigned int> indices;
    std::vector<Vertex> waterVertices;
    std::vector<unsigned int> waterIndices;
    
    ChunkMeshData(int x, int z) : chunkX(x), chunkZ(z) {}
};

// Chunk data container
struct ChunkData {
    Chunk* chunk;
    bool hasGPUMesh;
    unsigned int VAO, VBO, EBO;          // Solid blocks
    unsigned int waterVAO, waterVBO, waterEBO; // Water
    size_t indexCount;
    size_t waterIndexCount;
    
    ChunkData() : chunk(nullptr), hasGPUMesh(false), 
                  VAO(0), VBO(0), EBO(0), 
                  waterVAO(0), waterVBO(0), waterEBO(0),
                  indexCount(0), waterIndexCount(0) {}
    
    ~ChunkData() {
        if (hasGPUMesh) {
            glDeleteVertexArrays(1, &VAO);
            glDeleteBuffers(1, &VBO);
            glDeleteBuffers(1, &EBO);
            glDeleteVertexArrays(1, &waterVAO);
            glDeleteBuffers(1, &waterVBO);
            glDeleteBuffers(1, &waterEBO);
        }
        if (chunk) {
            delete chunk;
        }
    }
};

// Main async chunk loading system
class ChunkLoadingSystem {
public:
    ChunkLoadingSystem(unsigned int seed, int numWorkers = 4) 
        : generator(seed), shouldStop(false), maxUploadsPerFrame(2), chunkMapPtr(nullptr) {
        
        // Start worker threads
        for (int i = 0; i < numWorkers; i++) {
            workers.emplace_back(&ChunkLoadingSystem::workerThread, this);
        }
    }
    
    ~ChunkLoadingSystem() {
        // Signal threads to stop
        shouldStop = true;
        jobCondition.notify_all();
        
        // Wait for all threads to finish
        for (auto& worker : workers) {
            if (worker.joinable()) {
                worker.join();
            }
        }
        
        // Clean up any remaining data
        std::lock_guard<std::mutex> jobLock(jobMutex);
        std::lock_guard<std::mutex> completedLock(completedChunksMutex);
        std::lock_guard<std::mutex> readyLock(readyMeshesMutex);
        
        while (!completedChunks.empty()) {
            delete completedChunks.front();
            completedChunks.pop();
        }
        
        while (!readyMeshes.empty()) {
            delete readyMeshes.front();
            readyMeshes.pop();
        }
    }
    
    // Request a chunk to be loaded (main thread)
    void requestChunk(int chunkX, int chunkZ, int playerChunkX, int playerChunkZ) {
        int dx = chunkX - playerChunkX;
        int dz = chunkZ - playerChunkZ;
        int distSq = dx * dx + dz * dz;
        
        std::lock_guard<std::mutex> lock(jobMutex);
        jobQueue.push(ChunkJob(JobType::GENERATE_BLOCKS, chunkX, chunkZ, distSq));
        jobCondition.notify_one();
    }
    
    // Update system - call once per frame from main thread
    // Returns true if any chunks were uploaded
    bool update(std::map<std::pair<int, int>, ChunkData*>& chunkMap, 
                const std::vector<Chunk*>& loadedChunks) {
        // Update pointer for worker threads
        {
            std::lock_guard<std::mutex> lock(chunkMapMutex);
            chunkMapPtr = &chunkMap;
        }
        
        bool uploadedAny = false;
        int uploadsThisFrame = 0;
        
        // Process completed chunks (blocks generated)
        {
            std::lock_guard<std::mutex> lock(completedChunksMutex);
            while (!completedChunks.empty() && uploadsThisFrame < maxUploadsPerFrame) {
                Chunk* chunk = completedChunks.front();
                completedChunks.pop();
                
                // Store chunk data
                ChunkData* data = new ChunkData();
                data->chunk = chunk;
                chunkMap[{chunk->chunkX, chunk->chunkZ}] = data;
                
                // Queue mesh building job
                int dx = chunk->chunkX - lastPlayerChunkX;
                int dz = chunk->chunkZ - lastPlayerChunkZ;
                int distSq = dx * dx + dz * dz;
                
                ChunkJob meshJob(JobType::BUILD_MESH, chunk->chunkX, chunk->chunkZ, distSq);
                meshJob.chunk = chunk;
                
                {
                    std::lock_guard<std::mutex> jobLock(jobMutex);
                    jobQueue.push(meshJob);
                    jobCondition.notify_one();
                }
                
                // Remesh neighboring chunks to remove faces touching this new chunk
                remeshNeighbors(chunk->chunkX, chunk->chunkZ, chunkMap);
            }
        }
        
        // Process ready meshes (limited uploads per frame)
        {
            std::lock_guard<std::mutex> lock(readyMeshesMutex);
            while (!readyMeshes.empty() && uploadsThisFrame < maxUploadsPerFrame) {
                ChunkMeshData* meshData = readyMeshes.front();
                readyMeshes.pop();
                
                // Find the chunk data
                auto it = chunkMap.find({meshData->chunkX, meshData->chunkZ});
                if (it != chunkMap.end() && !it->second->hasGPUMesh) {
                    uploadMeshToGPU(it->second, meshData);
                    uploadsThisFrame++;
                    uploadedAny = true;
                }
                
                delete meshData;
            }
        }
        
        return uploadedAny;
    }
    
    // Update player position for priority sorting
    void setPlayerChunk(int chunkX, int chunkZ) {
        lastPlayerChunkX = chunkX;
        lastPlayerChunkZ = chunkZ;
    }
    
    // Get number of pending jobs
    int getPendingJobCount() {
        std::lock_guard<std::mutex> lock(jobMutex);
        return jobQueue.size();
    }
    
    // Get number of meshes ready to upload
    int getReadyMeshCount() {
        std::lock_guard<std::mutex> lock(readyMeshesMutex);
        return readyMeshes.size();
    }
    
private:
    WorldGenerator generator;
    std::vector<std::thread> workers;
    std::atomic<bool> shouldStop;
    
    // Job queue with priority (closest chunks first)
    std::priority_queue<ChunkJob> jobQueue;
    std::mutex jobMutex;
    std::condition_variable jobCondition;
    
    // Completed chunks (blocks generated, ready for meshing)
    std::queue<Chunk*> completedChunks;
    std::mutex completedChunksMutex;
    
    // Ready meshes (waiting for GPU upload)
    std::queue<ChunkMeshData*> readyMeshes;
    std::mutex readyMeshesMutex;
    
    // Upload throttling
    int maxUploadsPerFrame;
    
    // Player tracking for priority
    std::atomic<int> lastPlayerChunkX{0};
    std::atomic<int> lastPlayerChunkZ{0};
    
    // ChunkMap reference for cross-chunk face culling
    std::map<std::pair<int, int>, ChunkData*>* chunkMapPtr;
    std::mutex chunkMapMutex;
    
    // Remesh neighboring chunks when a new chunk is added
    void remeshNeighbors(int chunkX, int chunkZ, std::map<std::pair<int, int>, ChunkData*>& chunkMap) {
        // Check all 4 adjacent neighbors (N, S, E, W)
        int neighbors[4][2] = {{0, 1}, {0, -1}, {1, 0}, {-1, 0}};
        
        for (int i = 0; i < 4; i++) {
            int nx = chunkX + neighbors[i][0];
            int nz = chunkZ + neighbors[i][1];
            
            auto it = chunkMap.find({nx, nz});
            if (it != chunkMap.end() && it->second->hasGPUMesh && it->second->chunk) {
                // Delete old GPU resources
                glDeleteVertexArrays(1, &it->second->VAO);
                glDeleteBuffers(1, &it->second->VBO);
                glDeleteBuffers(1, &it->second->EBO);
                glDeleteVertexArrays(1, &it->second->waterVAO);
                glDeleteBuffers(1, &it->second->waterVBO);
                glDeleteBuffers(1, &it->second->waterEBO);
                
                // Queue remesh job for this neighbor
                int dx = nx - lastPlayerChunkX;
                int dz = nz - lastPlayerChunkZ;
                int distSq = dx * dx + dz * dz;
                
                ChunkJob meshJob(JobType::BUILD_MESH, nx, nz, distSq);
                meshJob.chunk = it->second->chunk;
                
                // Mark mesh as needing update
                it->second->hasGPUMesh = false;
                
                std::lock_guard<std::mutex> jobLock(jobMutex);
                jobQueue.push(meshJob);
                jobCondition.notify_one();
            }
        }
    }
    
    // Worker thread loop
    void workerThread() {
        while (!shouldStop) {
            ChunkJob job(JobType::GENERATE_BLOCKS, 0, 0, 0);
            
            // Get next job
            {
                std::unique_lock<std::mutex> lock(jobMutex);
                jobCondition.wait(lock, [this] { 
                    return shouldStop || !jobQueue.empty(); 
                });
                
                if (shouldStop) break;
                
                if (!jobQueue.empty()) {
                    job = jobQueue.top();
                    jobQueue.pop();
                } else {
                    continue;
                }
            }
            
            // Process job based on type
            if (job.type == JobType::GENERATE_BLOCKS) {
                // Generate chunk terrain
                Chunk* chunk = new Chunk(job.chunkX, job.chunkZ);
                generator.generateChunk(*chunk);
                
                // Add to completed queue
                {
                    std::lock_guard<std::mutex> lock(completedChunksMutex);
                    completedChunks.push(chunk);
                }
            }
            else if (job.type == JobType::BUILD_MESH) {
                // Build mesh from chunk
                if (job.chunk) {
                    ChunkMeshData* meshData = new ChunkMeshData(job.chunkX, job.chunkZ);
                    
                    // Get thread-safe copy of chunkMap pointer
                    std::map<std::pair<int, int>, ChunkData*>* mapPtr = nullptr;
                    {
                        std::lock_guard<std::mutex> lock(chunkMapMutex);
                        mapPtr = chunkMapPtr;
                    }
                    
                    // Build mesh with cross-chunk checking if map available
                    if (mapPtr) {
                        std::lock_guard<std::mutex> lock(chunkMapMutex);
                        buildChunkMesh(job.chunk, meshData, *mapPtr);
                    } else {
                        // Fallback: build without cross-chunk checking
                        std::map<std::pair<int, int>, ChunkData*> emptyMap;
                        buildChunkMesh(job.chunk, meshData, emptyMap);
                    }
                    
                    // Add to ready queue
                    {
                        std::lock_guard<std::mutex> lock(readyMeshesMutex);
                        readyMeshes.push(meshData);
                    }
                }
            }
        }
    }
    
    // Check if a block exists at world coordinates (with neighbor chunk support)
    BlockType getBlockAt(int worldX, int worldY, int worldZ, const Chunk* mainChunk, 
                         const std::map<std::pair<int, int>, ChunkData*>& chunkMap) {
        if (worldY < 0 || worldY >= WORLD_HEIGHT) {
            return BlockType::AIR;
        }
        
        int chunkX = worldX >= 0 ? worldX / CHUNK_SIZE : (worldX - CHUNK_SIZE + 1) / CHUNK_SIZE;
        int chunkZ = worldZ >= 0 ? worldZ / CHUNK_SIZE : (worldZ - CHUNK_SIZE + 1) / CHUNK_SIZE;
        int localX = worldX - chunkX * CHUNK_SIZE;
        int localZ = worldZ - chunkZ * CHUNK_SIZE;
        
        // Check if it's the main chunk
        if (chunkX == mainChunk->chunkX && chunkZ == mainChunk->chunkZ) {
            return mainChunk->getBlock(localX, worldY, localZ);
        }
        
        // Check neighbor chunks
        auto it = chunkMap.find({chunkX, chunkZ});
        if (it != chunkMap.end() && it->second->chunk) {
            return it->second->chunk->getBlock(localX, worldY, localZ);
        }
        
        return BlockType::AIR; // Chunk not loaded yet
    }
    
    // Check if face should be visible (with cross-chunk checking)
    bool isFaceVisibleCrossChunk(const Chunk* chunk, int x, int y, int z, 
                                  int dx, int dy, int dz, BlockType currentBlock,
                                  const std::map<std::pair<int, int>, ChunkData*>& chunkMap) {
        int worldX = chunk->chunkX * CHUNK_SIZE + x;
        int worldY = y;
        int worldZ = chunk->chunkZ * CHUNK_SIZE + z;
        
        int neighborWorldX = worldX + dx;
        int neighborWorldY = worldY + dy;
        int neighborWorldZ = worldZ + dz;
        
        BlockType neighbor = getBlockAt(neighborWorldX, neighborWorldY, neighborWorldZ, chunk, chunkMap);
        
        // Water blocks don't show faces against other water blocks
        if (currentBlock == BlockType::WATER && neighbor == BlockType::WATER) {
            return false;
        }
        
        // Show face if neighbor is air
        if (neighbor == BlockType::AIR) return true;
        
        // For non-water blocks, show face if neighbor is water
        if (currentBlock != BlockType::WATER && neighbor == BlockType::WATER) return true;
        
        // Don't show faces between solid blocks
        return false;
    }
    
    // Build mesh for a single chunk (with neighbor awareness)
    void buildChunkMesh(const Chunk* chunk, ChunkMeshData* meshData, 
                        const std::map<std::pair<int, int>, ChunkData*>& chunkMap) {
        MeshBuilder builder;
        
        // Build mesh for this chunk
        for (int x = 0; x < CHUNK_SIZE; x++) {
            for (int y = 0; y < WORLD_HEIGHT; y++) {
                for (int z = 0; z < CHUNK_SIZE; z++) {
                    BlockType block = chunk->getBlock(x, y, z);
                    
                    if (block == BlockType::AIR) continue;
                    
                    float r, g, b, a;
                    getBlockColor(block, r, g, b, a);
                    
                    float worldX = chunk->chunkX * CHUNK_SIZE + x;
                    float worldY = y;
                    float worldZ = chunk->chunkZ * CHUNK_SIZE + z;
                    
                    bool isWater = (block == BlockType::WATER);
                    
                    // Check each face with cross-chunk checking
                    if (isFaceVisibleCrossChunk(chunk, x, y, z, 0, 0, 1, block, chunkMap))
                        builder.addFace(worldX, worldY, worldZ, 0, r, g, b, a, isWater);
                    if (isFaceVisibleCrossChunk(chunk, x, y, z, 0, 0, -1, block, chunkMap))
                        builder.addFace(worldX, worldY, worldZ, 1, r, g, b, a, isWater);
                    if (isFaceVisibleCrossChunk(chunk, x, y, z, -1, 0, 0, block, chunkMap))
                        builder.addFace(worldX, worldY, worldZ, 2, r, g, b, a, isWater);
                    if (isFaceVisibleCrossChunk(chunk, x, y, z, 1, 0, 0, block, chunkMap))
                        builder.addFace(worldX, worldY, worldZ, 3, r, g, b, a, isWater);
                    if (isFaceVisibleCrossChunk(chunk, x, y, z, 0, 1, 0, block, chunkMap))
                        builder.addFace(worldX, worldY, worldZ, 4, r, g, b, a, isWater);
                    if (isFaceVisibleCrossChunk(chunk, x, y, z, 0, -1, 0, block, chunkMap))
                        builder.addFace(worldX, worldY, worldZ, 5, r, g, b, a, isWater);
                }
            }
        }
        
        // Copy mesh data
        meshData->vertices = std::move(builder.vertices);
        meshData->indices = std::move(builder.indices);
        meshData->waterVertices = std::move(builder.waterVertices);
        meshData->waterIndices = std::move(builder.waterIndices);
    }
    
    // Upload mesh to GPU (main thread only!)
    void uploadMeshToGPU(ChunkData* data, ChunkMeshData* meshData) {
        // Create and upload solid blocks
        glGenVertexArrays(1, &data->VAO);
        glGenBuffers(1, &data->VBO);
        glGenBuffers(1, &data->EBO);
        
        glBindVertexArray(data->VAO);
        
        glBindBuffer(GL_ARRAY_BUFFER, data->VBO);
        glBufferData(GL_ARRAY_BUFFER, meshData->vertices.size() * sizeof(Vertex), 
                     meshData->vertices.data(), GL_STATIC_DRAW);
        
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, data->EBO);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, meshData->indices.size() * sizeof(unsigned int), 
                     meshData->indices.data(), GL_STATIC_DRAW);
        
        // Position attribute
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)0);
        glEnableVertexAttribArray(0);
        // Color attribute
        glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)(3 * sizeof(float)));
        glEnableVertexAttribArray(1);
        // Normal attribute
        glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)(7 * sizeof(float)));
        glEnableVertexAttribArray(2);
        
        data->indexCount = meshData->indices.size();
        
        // Create and upload water
        glGenVertexArrays(1, &data->waterVAO);
        glGenBuffers(1, &data->waterVBO);
        glGenBuffers(1, &data->waterEBO);
        
        glBindVertexArray(data->waterVAO);
        
        glBindBuffer(GL_ARRAY_BUFFER, data->waterVBO);
        glBufferData(GL_ARRAY_BUFFER, meshData->waterVertices.size() * sizeof(Vertex), 
                     meshData->waterVertices.data(), GL_STATIC_DRAW);
        
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, data->waterEBO);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, meshData->waterIndices.size() * sizeof(unsigned int), 
                     meshData->waterIndices.data(), GL_STATIC_DRAW);
        
        // Position attribute
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)0);
        glEnableVertexAttribArray(0);
        // Color attribute
        glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)(3 * sizeof(float)));
        glEnableVertexAttribArray(1);
        // Normal attribute
        glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)(7 * sizeof(float)));
        glEnableVertexAttribArray(2);
        
        data->waterIndexCount = meshData->waterIndices.size();
        
        glBindVertexArray(0);
        data->hasGPUMesh = true;
    }
};

// Helper function to generate spiral order for chunk loading
std::vector<std::pair<int, int>> generateSpiralOrder(int centerX, int centerZ, int radius) {
    std::vector<std::pair<int, int>> positions;
    
    // Start at center
    positions.push_back({centerX, centerZ});
    
    // Spiral outward
    for (int r = 1; r <= radius; r++) {
        // Start at bottom-left of the ring
        int x = centerX - r;
        int z = centerZ - r;
        
        // Right edge
        for (int i = 0; i < 2 * r; i++) {
            positions.push_back({x, z});
            x++;
        }
        
        // Top edge
        for (int i = 0; i < 2 * r; i++) {
            positions.push_back({x, z});
            z++;
        }
        
        // Left edge
        for (int i = 0; i < 2 * r; i++) {
            positions.push_back({x, z});
            x--;
        }
        
        // Bottom edge
        for (int i = 0; i < 2 * r; i++) {
            positions.push_back({x, z});
            z--;
        }
    }
    
    return positions;
}

#endif // CHUNK_LOADING_SYSTEM_H
