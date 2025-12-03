#ifndef MESH_BUILDER_H
#define MESH_BUILDER_H

#include "World.h"
#include <vector>

struct Vertex {
    float x, y, z;      // Position
    float r, g, b, a;   // Color with alpha
    float nx, ny, nz;   // Normal
};

// Color palette for different block types
void getBlockColor(BlockType block, float& r, float& g, float& b, float& a) {
    a = 1.0f; // Default opaque
    switch(block) {
        case BlockType::GRASS:
            r = 0.2f; g = 0.8f; b = 0.2f;
            break;
        case BlockType::DIRT:
            r = 0.6f; g = 0.4f; b = 0.2f;
            break;
        case BlockType::STONE:
            r = 0.5f; g = 0.5f; b = 0.5f;
            break;
        case BlockType::SAND:
            r = 0.9f; g = 0.85f; b = 0.6f;
            break;
        case BlockType::WATER:
            r = 0.2f; g = 0.4f; b = 0.8f;
            a = 0.6f; // Transparent water
            break;
        case BlockType::WOOD:
            r = 0.4f; g = 0.25f; b = 0.1f;
            break;
        case BlockType::LEAVES:
            r = 0.1f; g = 0.6f; b = 0.1f;
            break;
        case BlockType::COAL_ORE:
            r = 0.3f; g = 0.3f; b = 0.3f;
            break;
        case BlockType::IRON_ORE:
            r = 0.7f; g = 0.6f; b = 0.5f;
            break;
        default:
            r = 1.0f; g = 0.0f; b = 1.0f; // Magenta for unknown
            break;
    }
}

class MeshBuilder {
public:
    std::vector<Vertex> vertices;
    std::vector<unsigned int> indices;
    std::vector<Vertex> waterVertices;
    std::vector<unsigned int> waterIndices;
    
    void clear() {
        vertices.clear();
        indices.clear();
        waterVertices.clear();
        waterIndices.clear();
    }
    
    bool isFaceVisible(const Chunk& chunk, int x, int y, int z, int dx, int dy, int dz, BlockType currentBlock) {
        int nx = x + dx;
        int ny = y + dy;
        int nz = z + dz;
        
        // Check bounds
        if (nx < 0 || nx >= CHUNK_SIZE || ny < 0 || ny >= WORLD_HEIGHT || nz < 0 || nz >= CHUNK_SIZE) {
            return true; // Show faces at chunk boundaries
        }
        
        BlockType neighbor = chunk.getBlock(nx, ny, nz);
        
        // Water blocks don't show faces against other water blocks
        if (currentBlock == BlockType::WATER && neighbor == BlockType::WATER) {
            return false;
        }
        
        // Show face if neighbor is air
        if (neighbor == BlockType::AIR) return true;
        
        // For non-water blocks, show face if neighbor is water (so terrain shows through water)
        if (currentBlock != BlockType::WATER && neighbor == BlockType::WATER) return true;
        
        // Don't show faces between solid blocks
        return false;
    }
    
    void addFace(float x, float y, float z, int face, float r, float g, float b, float a, bool isWater = false) {
        std::vector<Vertex>& targetVertices = isWater ? waterVertices : vertices;
        std::vector<unsigned int>& targetIndices = isWater ? waterIndices : indices;
        unsigned int startIndex = targetVertices.size();
        
        // Cube faces: 0=front, 1=back, 2=left, 3=right, 4=top, 5=bottom
        float positions[6][4][3] = {
            // Front (Z+)
            {{x, y, z+1}, {x+1, y, z+1}, {x+1, y+1, z+1}, {x, y+1, z+1}},
            // Back (Z-)
            {{x+1, y, z}, {x, y, z}, {x, y+1, z}, {x+1, y+1, z}},
            // Left (X-)
            {{x, y, z}, {x, y, z+1}, {x, y+1, z+1}, {x, y+1, z}},
            // Right (X+)
            {{x+1, y, z+1}, {x+1, y, z}, {x+1, y+1, z}, {x+1, y+1, z+1}},
            // Top (Y+)
            {{x, y+1, z+1}, {x+1, y+1, z+1}, {x+1, y+1, z}, {x, y+1, z}},
            // Bottom (Y-)
            {{x, y, z}, {x+1, y, z}, {x+1, y, z+1}, {x, y, z+1}}
        };
        
        float normals[6][3] = {
            {0, 0, 1},   // Front
            {0, 0, -1},  // Back
            {-1, 0, 0},  // Left
            {1, 0, 0},   // Right
            {0, 1, 0},   // Top
            {0, -1, 0}   // Bottom
        };
        
        // Add slight shading variation based on face
        float shade = 1.0f;
        if (face == 1) shade = 0.8f;      // Back darker
        if (face == 2 || face == 3) shade = 0.9f; // Sides slightly darker
        if (face == 5) shade = 0.6f;      // Bottom darker
        
        for (int i = 0; i < 4; i++) {
            Vertex v;
            v.x = positions[face][i][0];
            v.y = positions[face][i][1];
            v.z = positions[face][i][2];
            v.r = r * shade;
            v.g = g * shade;
            v.b = b * shade;
            v.a = a; // Alpha channel
            v.nx = normals[face][0];
            v.ny = normals[face][1];
            v.nz = normals[face][2];
            targetVertices.push_back(v);
        }
        
        // Two triangles per face
        targetIndices.push_back(startIndex);
        targetIndices.push_back(startIndex + 1);
        targetIndices.push_back(startIndex + 2);
        targetIndices.push_back(startIndex);
        targetIndices.push_back(startIndex + 2);
        targetIndices.push_back(startIndex + 3);
    }
    
    // Helper to get block from any chunk in the list
    BlockType getBlockFromChunks(const std::vector<Chunk*>& chunks, int worldX, int worldY, int worldZ) {
        if (worldY < 0 || worldY >= WORLD_HEIGHT) {
            return BlockType::AIR;
        }
        
        int chunkX = worldX >= 0 ? worldX / CHUNK_SIZE : (worldX - CHUNK_SIZE + 1) / CHUNK_SIZE;
        int chunkZ = worldZ >= 0 ? worldZ / CHUNK_SIZE : (worldZ - CHUNK_SIZE + 1) / CHUNK_SIZE;
        int localX = worldX - chunkX * CHUNK_SIZE;
        int localZ = worldZ - chunkZ * CHUNK_SIZE;
        
        for (const auto* chunk : chunks) {
            if (chunk->chunkX == chunkX && chunk->chunkZ == chunkZ) {
                return chunk->getBlock(localX, worldY, localZ);
            }
        }
        
        return BlockType::AIR; // Chunk not loaded
    }
    
    bool isFaceVisibleMultiChunk(const std::vector<Chunk*>& chunks, int worldX, int worldY, int worldZ, 
                                  int dx, int dy, int dz, BlockType currentBlock) {
        int nx = worldX + dx;
        int ny = worldY + dy;
        int nz = worldZ + dz;
        
        BlockType neighbor = getBlockFromChunks(chunks, nx, ny, nz);
        
        // Water blocks don't show faces against other water blocks
        if (currentBlock == BlockType::WATER && neighbor == BlockType::WATER) {
            return false;
        }
        
        // Show face if neighbor is air
        if (neighbor == BlockType::AIR) return true;
        
        // For non-water blocks, show face if neighbor is water (so terrain shows through water)
        if (currentBlock != BlockType::WATER && neighbor == BlockType::WATER) return true;
        
        // Don't show faces between solid blocks
        return false;
    }
    
    void buildChunkMesh(const Chunk& chunk) {
        for (int x = 0; x < CHUNK_SIZE; x++) {
            for (int y = 0; y < WORLD_HEIGHT; y++) {
                for (int z = 0; z < CHUNK_SIZE; z++) {
                    BlockType block = chunk.getBlock(x, y, z);
                    
                    // Skip air blocks
                    if (block == BlockType::AIR) continue;
                    
                    float r, g, b, a;
                    getBlockColor(block, r, g, b, a);
                    
                    float worldX = chunk.chunkX * CHUNK_SIZE + x;
                    float worldY = y;
                    float worldZ = chunk.chunkZ * CHUNK_SIZE + z;
                    
                    bool isWater = (block == BlockType::WATER);
                    
                    // Check each face and add if visible
                    if (isFaceVisible(chunk, x, y, z, 0, 0, 1, block))  // Front
                        addFace(worldX, worldY, worldZ, 0, r, g, b, a, isWater);
                    if (isFaceVisible(chunk, x, y, z, 0, 0, -1, block)) // Back
                        addFace(worldX, worldY, worldZ, 1, r, g, b, a, isWater);
                    if (isFaceVisible(chunk, x, y, z, -1, 0, 0, block)) // Left
                        addFace(worldX, worldY, worldZ, 2, r, g, b, a, isWater);
                    if (isFaceVisible(chunk, x, y, z, 1, 0, 0, block))  // Right
                        addFace(worldX, worldY, worldZ, 3, r, g, b, a, isWater);
                    if (isFaceVisible(chunk, x, y, z, 0, 1, 0, block))  // Top
                        addFace(worldX, worldY, worldZ, 4, r, g, b, a, isWater);
                    if (isFaceVisible(chunk, x, y, z, 0, -1, 0, block)) // Bottom
                        addFace(worldX, worldY, worldZ, 5, r, g, b, a, isWater);
                }
            }
        }
    }
    
    // Build mesh for multiple chunks
    void buildMultiChunkMesh(const std::vector<Chunk*>& chunks) {
        clear();
        for (Chunk* chunk : chunks) {
            if (chunk) {
                // Build mesh with cross-chunk neighbor checking
                for (int x = 0; x < CHUNK_SIZE; x++) {
                    for (int y = 0; y < WORLD_HEIGHT; y++) {
                        for (int z = 0; z < CHUNK_SIZE; z++) {
                            BlockType block = chunk->getBlock(x, y, z);
                            
                            // Skip air blocks
                            if (block == BlockType::AIR) continue;
                            
                            float r, g, b, a;
                            getBlockColor(block, r, g, b, a);
                            
                            int worldX = chunk->chunkX * CHUNK_SIZE + x;
                            int worldY = y;
                            int worldZ = chunk->chunkZ * CHUNK_SIZE + z;
                            
                            bool isWater = (block == BlockType::WATER);
                            
                            // Check each face and add if visible using cross-chunk checking
                            if (isFaceVisibleMultiChunk(chunks, worldX, worldY, worldZ, 0, 0, 1, block))  // Front
                                addFace(worldX, worldY, worldZ, 0, r, g, b, a, isWater);
                            if (isFaceVisibleMultiChunk(chunks, worldX, worldY, worldZ, 0, 0, -1, block)) // Back
                                addFace(worldX, worldY, worldZ, 1, r, g, b, a, isWater);
                            if (isFaceVisibleMultiChunk(chunks, worldX, worldY, worldZ, -1, 0, 0, block)) // Left
                                addFace(worldX, worldY, worldZ, 2, r, g, b, a, isWater);
                            if (isFaceVisibleMultiChunk(chunks, worldX, worldY, worldZ, 1, 0, 0, block))  // Right
                                addFace(worldX, worldY, worldZ, 3, r, g, b, a, isWater);
                            if (isFaceVisibleMultiChunk(chunks, worldX, worldY, worldZ, 0, 1, 0, block))  // Top
                                addFace(worldX, worldY, worldZ, 4, r, g, b, a, isWater);
                            if (isFaceVisibleMultiChunk(chunks, worldX, worldY, worldZ, 0, -1, 0, block)) // Bottom
                                addFace(worldX, worldY, worldZ, 5, r, g, b, a, isWater);
                        }
                    }
                }
            }
        }
    }
};

#endif // MESH_BUILDER_H
