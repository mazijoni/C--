#ifndef WORLD_H
#define WORLD_H

#include <vector>
#include <string>
#include <unordered_map>

// Block types in our Minecraft world
enum class BlockType {
    AIR,
    GRASS,
    DIRT,
    STONE,
    SAND,
    WATER,
    WOOD,
    LEAVES,
    COAL_ORE,
    IRON_ORE
};

// Biome types
enum class Biome {
    PLAINS,
    FOREST,
    DESERT,
    SNOW,
    OCEAN,
    MOUNTAINS
};

// Convert block type to character for visualization
char blockToChar(BlockType block) {
    switch(block) {
        case BlockType::AIR: return ' ';
        case BlockType::GRASS: return '#';
        case BlockType::DIRT: return '=';
        case BlockType::STONE: return 'O';
        case BlockType::SAND: return '.';
        case BlockType::WATER: return '~';
        case BlockType::WOOD: return '|';
        case BlockType::LEAVES: return '@';
        case BlockType::COAL_ORE: return 'c';
        case BlockType::IRON_ORE: return 'i';
        default: return '?';
    }
}

// Get biome name
std::string biomeToString(Biome biome) {
    switch(biome) {
        case Biome::PLAINS: return "Plains";
        case Biome::FOREST: return "Forest";
        case Biome::DESERT: return "Desert";
        case Biome::SNOW: return "Snow";
        case Biome::OCEAN: return "Ocean";
        case Biome::MOUNTAINS: return "Mountains";
        default: return "Unknown";
    }
}

// Chunk constants
const int CHUNK_SIZE = 16;
const int WORLD_HEIGHT = 128;
const int SEA_LEVEL = 64;

// A chunk is a 16x128x16 section of the world
struct Chunk {
    BlockType blocks[CHUNK_SIZE][WORLD_HEIGHT][CHUNK_SIZE];
    int chunkX, chunkZ;
    
    Chunk(int x, int z) : chunkX(x), chunkZ(z) {
        // Initialize all blocks to air
        for (int x = 0; x < CHUNK_SIZE; x++) {
            for (int y = 0; y < WORLD_HEIGHT; y++) {
                for (int z = 0; z < CHUNK_SIZE; z++) {
                    blocks[x][y][z] = BlockType::AIR;
                }
            }
        }
    }
    
    BlockType getBlock(int x, int y, int z) const {
        if (x < 0 || x >= CHUNK_SIZE || y < 0 || y >= WORLD_HEIGHT || z < 0 || z >= CHUNK_SIZE) {
            return BlockType::AIR;
        }
        return blocks[x][y][z];
    }
    
    void setBlock(int x, int y, int z, BlockType block) {
        if (x >= 0 && x < CHUNK_SIZE && y >= 0 && y < WORLD_HEIGHT && z >= 0 && z < CHUNK_SIZE) {
            blocks[x][y][z] = block;
        }
    }
};

#endif // WORLD_H
