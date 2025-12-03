#ifndef WORLD_GENERATOR_H
#define WORLD_GENERATOR_H

#include "World.h"
#include "PerlinNoise.h"
#include <cmath>
#include <random>

class WorldGenerator {
public:
    WorldGenerator(unsigned int seed) : 
        terrainNoise(seed),
        biomeNoise(seed + 1000),
        detailNoise(seed + 2000),
        caveNoise(seed + 3000),
        beachNoise(seed + 4000),
        seed(seed) {}
    
    void generateChunk(Chunk& chunk) {
        // First pass: Generate terrain height and biomes
        for (int x = 0; x < CHUNK_SIZE; x++) {
            for (int z = 0; z < CHUNK_SIZE; z++) {
                int worldX = chunk.chunkX * CHUNK_SIZE + x;
                int worldZ = chunk.chunkZ * CHUNK_SIZE + z;
                
                // Generate biome for this location
                Biome biome = getBiome(worldX, worldZ);
                
                // Generate base terrain height using multi-octave noise
                int height = getTerrainHeight(worldX, worldZ, biome);
                
                // Place blocks based on height and biome
                placeBlocks(chunk, x, z, height, biome, worldX, worldZ);
            }
        }
        
        // Second pass: Add cave systems using 3D noise
        generateCaves(chunk);
        
        // Third pass: Add beaches where land meets water
        generateBeaches(chunk);
        
        // Fourth pass: Add features (trees, ores, etc.)
        addFeatures(chunk);
    }
    
private:
    PerlinNoise terrainNoise;
    PerlinNoise biomeNoise;
    PerlinNoise detailNoise;
    PerlinNoise caveNoise;
    PerlinNoise beachNoise;
    unsigned int seed;
    
    // Biome determination using temperature and moisture (as per markdown guide)
    Biome getBiome(int worldX, int worldZ) {
        // Use larger scale for smoother biome transitions
        double biomeScale = 0.001;
        
        // Generate temperature and moisture using different noise offsets
        double temperature = biomeNoise.octaveNoise(worldX * biomeScale, worldZ * biomeScale, 4, 0.5);
        double moisture = biomeNoise.octaveNoise((worldX + 10000) * biomeScale, (worldZ + 10000) * biomeScale, 4, 0.5);
        
        // Normalize to 0-1 range
        temperature = (temperature + 1.0) / 2.0;
        moisture = (moisture + 1.0) / 2.0;
        
        // Determine biome based on temperature and moisture (from markdown guide)
        if (temperature < 0.2) {
            return Biome::SNOW;
        } else if (temperature < 0.4) {
            return moisture > 0.5 ? Biome::FOREST : Biome::PLAINS;
        } else if (temperature < 0.6) {
            return moisture > 0.6 ? Biome::FOREST : Biome::PLAINS;
        } else if (temperature < 0.8) {
            return moisture > 0.3 ? Biome::PLAINS : Biome::DESERT;
        } else {
            return Biome::DESERT;
        }
    }
    
    // Heightmap generation using multi-octave Perlin noise (from markdown guide)
    int getTerrainHeight(int worldX, int worldZ, Biome biome) {
        // Base terrain with multiple octaves for natural variation
        double scale = 0.004;  // Controls terrain frequency (smaller = more varied)
        
        // Use 6 octaves with persistence 0.5 for natural terrain (from markdown)
        double baseNoise = terrainNoise.octaveNoise(worldX * scale, worldZ * scale, 6, 0.5);
        
        // Mountain regions using different scale for large features
        double mountainScale = 0.002;
        double mountainNoise = terrainNoise.octaveNoise(worldX * mountainScale, worldZ * mountainScale, 5, 0.65);
        
        // Detail noise for smaller variations
        double detailScale = 0.015;
        double detail = detailNoise.octaveNoise(worldX * detailScale, worldZ * detailScale, 4, 0.5);
        
        // Combine noises based on biome characteristics
        double height = 0.0;
        double maxAmplitude = 35; // Increased base height variation
        
        switch(biome) {
            case Biome::MOUNTAINS:
                // More dramatic height variation with tall peaks
                height = baseNoise * 0.2 + mountainNoise * 0.7 + detail * 0.1;
                maxAmplitude = 60; // Much taller mountains
                break;
            case Biome::OCEAN:
                // Below sea level
                height = baseNoise * 0.5 - 0.5;
                maxAmplitude = 15;
                break;
            case Biome::PLAINS:
                // Gentle rolling hills
                height = baseNoise * 0.6 + detail * 0.3;
                maxAmplitude = 20; // Slightly higher hills
                break;
            case Biome::FOREST:
                // Moderate hills
                height = baseNoise * 0.6 + mountainNoise * 0.2 + detail * 0.2;
                maxAmplitude = 35; // More varied terrain
                break;
            case Biome::DESERT:
                // Sand dunes with extra detail
                height = baseNoise * 0.5 + detail * 0.3;
                maxAmplitude = 25;
                break;
            case Biome::SNOW:
                // Mountain-like terrain with high peaks
                height = baseNoise * 0.3 + mountainNoise * 0.6 + detail * 0.1;
                maxAmplitude = 55; // Tall snowy mountains
                break;
        }
        
        // Convert to actual height (sea level is at 64)
        int terrainHeight = SEA_LEVEL + (int)(height * maxAmplitude);
        return std::max(1, std::min(terrainHeight, WORLD_HEIGHT - 1));
    }
    
    // Block placement with proper layering (from markdown guide)
    void placeBlocks(Chunk& chunk, int x, int z, int height, Biome biome, int worldX, int worldZ) {
        // Bedrock at the very bottom (always)
        chunk.setBlock(x, 0, z, BlockType::STONE);
        
        // Determine block types based on biome
        BlockType surfaceBlock = getSurfaceBlock(biome);
        BlockType subSurfaceBlock = (biome == Biome::DESERT) ? BlockType::SAND : BlockType::DIRT;
        
        // Fill from bottom to terrain height with proper layers (from markdown guide)
        for (int y = 1; y < height && y < WORLD_HEIGHT; y++) {
            if (y < height - 4) {
                // Deep stone layer (4+ blocks below surface)
                chunk.setBlock(x, y, z, BlockType::STONE);
            } else if (y < height - 1) {
                // Subsurface layer (1-3 blocks below surface)
                chunk.setBlock(x, y, z, subSurfaceBlock);
            } else if (y == height - 1) {
                // Surface block (top layer)
                chunk.setBlock(x, y, z, surfaceBlock);
            }
        }
        
        // Fill with water if below sea level (from markdown guide)
        if (height <= SEA_LEVEL) {
            for (int y = height; y <= SEA_LEVEL && y < WORLD_HEIGHT; y++) {
                chunk.setBlock(x, y, z, BlockType::WATER);
            }
        }
    }
    
    BlockType getSurfaceBlock(Biome biome) {
        switch(biome) {
            case Biome::DESERT:
                return BlockType::SAND;
            case Biome::OCEAN:
                return BlockType::SAND;
            case Biome::SNOW:
                return BlockType::GRASS; // Could add SNOW block type
            default:
                return BlockType::GRASS;
        }
    }
    
    // Cave generation using 3D noise (from markdown guide - Next Steps)
    void generateCaves(Chunk& chunk) {
        double caveScale = 0.05;
        double caveThreshold = 0.6; // Higher = fewer caves
        
        for (int x = 0; x < CHUNK_SIZE; x++) {
            for (int z = 0; z < CHUNK_SIZE; z++) {
                int worldX = chunk.chunkX * CHUNK_SIZE + x;
                int worldZ = chunk.chunkZ * CHUNK_SIZE + z;
                
                for (int y = 1; y < WORLD_HEIGHT - 1; y++) {
                    // Don't generate caves near the surface or below sea level
                    if (y > SEA_LEVEL - 5 || y < 5) continue;
                    
                    BlockType currentBlock = chunk.getBlock(x, y, z);
                    
                    // Only carve through solid blocks
                    if (currentBlock == BlockType::STONE || currentBlock == BlockType::DIRT) {
                        // Use 3D noise for cave generation
                        double caveNoise1 = caveNoise.noise(worldX * caveScale, y * caveScale, worldZ * caveScale);
                        double caveNoise2 = caveNoise.noise((worldX + 1000) * caveScale, (y + 1000) * caveScale, worldZ * caveScale);
                        
                        // Create caves where noise values are high
                        if (caveNoise1 > caveThreshold && caveNoise2 > caveThreshold) {
                            chunk.setBlock(x, y, z, BlockType::AIR);
                        }
                    }
                }
            }
        }
    }
    
    // Beach generation - adds sand patches where land meets water
    void generateBeaches(Chunk& chunk) {
        double beachScale = 0.04; // Scale for patchy beach noise (smaller = bigger patches)
        double beachThreshold = 0.2; // Higher = less beach coverage
        
        for (int x = 0; x < CHUNK_SIZE; x++) {
            for (int z = 0; z < CHUNK_SIZE; z++) {
                int worldX = chunk.chunkX * CHUNK_SIZE + x;
                int worldZ = chunk.chunkZ * CHUNK_SIZE + z;
                
                // Check blocks near sea level for beach generation
                for (int y = SEA_LEVEL - 3; y <= SEA_LEVEL + 3; y++) {
                    if (y < 1 || y >= WORLD_HEIGHT) continue;
                    
                    BlockType currentBlock = chunk.getBlock(x, y, z);
                    
                    // Only convert grass, dirt, or stone near water
                    if (currentBlock != BlockType::GRASS && 
                        currentBlock != BlockType::DIRT && 
                        currentBlock != BlockType::STONE) {
                        continue;
                    }
                    
                    // Check if this block is near water (within 3 blocks horizontally)
                    bool nearWater = false;
                    for (int dx = -3; dx <= 3 && !nearWater; dx++) {
                        for (int dz = -3; dz <= 3 && !nearWater; dz++) {
                            int checkX = x + dx;
                            int checkZ = z + dz;
                            
                            // Check within chunk bounds
                            if (checkX >= 0 && checkX < CHUNK_SIZE && 
                                checkZ >= 0 && checkZ < CHUNK_SIZE) {
                                // Check if there's water at or near this height
                                for (int dy = -1; dy <= 1; dy++) {
                                    int checkY = y + dy;
                                    if (checkY >= 0 && checkY < WORLD_HEIGHT) {
                                        if (chunk.getBlock(checkX, checkY, checkZ) == BlockType::WATER) {
                                            nearWater = true;
                                            break;
                                        }
                                    }
                                }
                            }
                        }
                    }
                    
                    // If near water, use noise to create patchy beaches
                    if (nearWater) {
                        double beachNoise1 = beachNoise.noise(worldX * beachScale, worldZ * beachScale, y * 0.1);
                        
                        // Create patchy beach effect - not continuous sand
                        if (beachNoise1 > beachThreshold) {
                            chunk.setBlock(x, y, z, BlockType::SAND);
                            
                            // Also convert the block below for more natural look
                            if (y > 0 && (chunk.getBlock(x, y - 1, z) == BlockType::DIRT || 
                                          chunk.getBlock(x, y - 1, z) == BlockType::GRASS)) {
                                chunk.setBlock(x, y - 1, z, BlockType::SAND);
                            }
                        }
                    }
                }
            }
        }
    }
    
    // Add features: trees, ores, vegetation (from markdown guide)
    void addFeatures(Chunk& chunk) {
        std::mt19937 rng(seed + chunk.chunkX * 73856093 + chunk.chunkZ * 19349663);
        std::uniform_real_distribution<double> dist(0.0, 1.0);
        
        // Track tree positions for spacing
        std::vector<std::pair<int, int>> treePosInChunk;
        
        // Ore generation with height-based distribution (from markdown guide)
        for (int x = 0; x < CHUNK_SIZE; x++) {
            for (int z = 0; z < CHUNK_SIZE; z++) {
                for (int y = 1; y < WORLD_HEIGHT - 1; y++) {
                    if (chunk.getBlock(x, y, z) == BlockType::STONE) {
                        double roll = dist(rng);
                        
                        // Coal ore - common, any stone depth (from guide: common)
                        if (roll < 0.015) {
                            chunk.setBlock(x, y, z, BlockType::COAL_ORE);
                        }
                        // Iron ore - medium depth only (below y=64)
                        else if (roll < 0.02 && y < 64) {
                            chunk.setBlock(x, y, z, BlockType::IRON_ORE);
                        }
                    }
                }
            }
        }
        
        // Tree and vegetation generation
        for (int x = 1; x < CHUNK_SIZE - 1; x++) {
            for (int z = 1; z < CHUNK_SIZE - 1; z++) {
                int worldX = chunk.chunkX * CHUNK_SIZE + x;
                int worldZ = chunk.chunkZ * CHUNK_SIZE + z;
                Biome biome = getBiome(worldX, worldZ);
                
                // Find surface block
                int surfaceY = -1;
                for (int y = WORLD_HEIGHT - 1; y > 0; y--) {
                    BlockType block = chunk.getBlock(x, y, z);
                    if (block == BlockType::GRASS || block == BlockType::SAND) {
                        surfaceY = y;
                        break;
                    }
                }
                
                // Only place trees on valid surface blocks (not in water)
                if (surfaceY > 0 && surfaceY >= SEA_LEVEL && surfaceY < WORLD_HEIGHT - 10) {
                    // Check if there's enough spacing from other trees
                    bool hasSpacing = true;
                    for (const auto& treePos : treePosInChunk) {
                        int dx = x - treePos.first;
                        int dz = z - treePos.second;
                        int distance = std::max(std::abs(dx), std::abs(dz)); // Chebyshev distance
                        if (distance < 4) { // At least 3 blocks spacing (4 means 3 empty blocks between)
                            hasSpacing = false;
                            break;
                        }
                    }
                    
                    if (hasSpacing) {
                        // Tree generation based on biome (from markdown guide)
                        if (biome == Biome::FOREST) {
                            // Forests have many trees
                            if (dist(rng) < 0.08) {
                                generateTree(chunk, x, surfaceY, z, rng);
                                treePosInChunk.push_back({x, z});
                            }
                        } else if (biome == Biome::PLAINS) {
                            // Plains have occasional trees
                            if (dist(rng) < 0.02) {
                                generateTree(chunk, x, surfaceY, z, rng);
                                treePosInChunk.push_back({x, z});
                            }
                        }
                    }
                }
            }
        }
    }
    
    // Improved tree generation (from markdown guide)
    void generateTree(Chunk& chunk, int x, int y, int z, std::mt19937& rng) {
        std::uniform_int_distribution<int> heightDist(4, 7);
        std::uniform_int_distribution<int> sizeDist(2, 3);
        int treeHeight = heightDist(rng);
        int leafSize = sizeDist(rng);
        
        // Place tree one block above the surface
        y = y + 1;
        
        // Generate tree trunk
        for (int i = 0; i < treeHeight && y + i < WORLD_HEIGHT; i++) {
            chunk.setBlock(x, y + i, z, BlockType::WOOD);
        }
        
        // Generate leaves with rounded top (multiple layers)
        int leafY = y + treeHeight - 2;
        
        // Top layer - small cap
        for (int dx = -1; dx <= 1; dx++) {
            for (int dz = -1; dz <= 1; dz++) {
                int lx = x + dx;
                int ly = leafY + 3;
                int lz = z + dz;
                
                if (lx >= 0 && lx < CHUNK_SIZE && lz >= 0 && lz < CHUNK_SIZE && ly < WORLD_HEIGHT) {
                    if (abs(dx) + abs(dz) <= 1) { // Cross pattern on top
                        BlockType current = chunk.getBlock(lx, ly, lz);
                        if (current == BlockType::AIR) {
                            chunk.setBlock(lx, ly, lz, BlockType::LEAVES);
                        }
                    }
                }
            }
        }
        
        // Middle and lower layers - fuller, extending to ground
        for (int dx = -leafSize; dx <= leafSize; dx++) {
            for (int dy = 0; dy <= 2; dy++) {
                for (int dz = -leafSize; dz <= leafSize; dz++) {
                    int lx = x + dx;
                    int ly = leafY + dy;
                    int lz = z + dz;
                    
                    // Check bounds
                    if (lx >= 0 && lx < CHUNK_SIZE && lz >= 0 && lz < CHUNK_SIZE && ly < WORLD_HEIGHT) {
                        // Create rounded leaf cluster (not flat on top)
                        double dist = sqrt(dx*dx + dy*dy*0.5 + dz*dz);
                        if (dist < leafSize + 0.5) {
                            BlockType current = chunk.getBlock(lx, ly, lz);
                            // Only place leaves in air (not replacing trunk)
                            if (current == BlockType::AIR) {
                                chunk.setBlock(lx, ly, lz, BlockType::LEAVES);
                            }
                        }
                    }
                }
            }
        }
    }
};

#endif // WORLD_GENERATOR_H