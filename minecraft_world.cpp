#include <iostream>
#include <iomanip>
#include <string>
#include <ctime>
#include "World.h"
#include "WorldGenerator.h"

void printChunkSlice(const Chunk& chunk, int sliceY) {
    std::cout << "\n========================================\n";
    std::cout << "Chunk (" << chunk.chunkX << ", " << chunk.chunkZ << ") - Y Level: " << sliceY << "\n";
    std::cout << "========================================\n";
    
    for (int z = 0; z < CHUNK_SIZE; z++) {
        for (int x = 0; x < CHUNK_SIZE; x++) {
            std::cout << blockToChar(chunk.getBlock(x, sliceY, z));
        }
        std::cout << "\n";
    }
}

void printChunkCrossSection(const Chunk& chunk, int sliceZ) {
    std::cout << "\n========================================\n";
    std::cout << "Chunk (" << chunk.chunkX << ", " << chunk.chunkZ << ") - Cross Section Z=" << sliceZ << "\n";
    std::cout << "========================================\n";
    std::cout << "Height: " << WORLD_HEIGHT << " blocks\n\n";
    
    // Print from top to bottom (reverse Y)
    for (int y = WORLD_HEIGHT - 1; y >= 0; y--) {
        // Only print non-empty rows (skip all-air rows at top)
        bool hasBlocks = false;
        for (int x = 0; x < CHUNK_SIZE; x++) {
            if (chunk.getBlock(x, y, sliceZ) != BlockType::AIR) {
                hasBlocks = true;
                break;
            }
        }
        
        if (hasBlocks || y <= SEA_LEVEL + 10) {
            std::cout << std::setw(3) << y << " |";
            for (int x = 0; x < CHUNK_SIZE; x++) {
                std::cout << blockToChar(chunk.getBlock(x, y, sliceZ));
            }
            std::cout << "|\n";
        }
    }
    std::cout << "    +";
    for (int x = 0; x < CHUNK_SIZE; x++) {
        std::cout << "-";
    }
    std::cout << "+\n";
}

void analyzeChunk(const Chunk& chunk) {
    int blockCounts[20] = {0}; // Enough for our block types
    
    for (int x = 0; x < CHUNK_SIZE; x++) {
        for (int y = 0; y < WORLD_HEIGHT; y++) {
            for (int z = 0; z < CHUNK_SIZE; z++) {
                blockCounts[static_cast<int>(chunk.getBlock(x, y, z))]++;
            }
        }
    }
    
    std::cout << "\n========================================\n";
    std::cout << "Block Statistics for Chunk (" << chunk.chunkX << ", " << chunk.chunkZ << ")\n";
    std::cout << "========================================\n";
    
    const char* blockNames[] = {
        "Air", "Grass", "Dirt", "Stone", "Sand", "Water", 
        "Wood", "Leaves", "Coal Ore", "Iron Ore"
    };
    
    for (int i = 0; i < 10; i++) {
        if (blockCounts[i] > 0) {
            std::cout << std::setw(12) << blockNames[i] << ": " 
                      << std::setw(6) << blockCounts[i] << " blocks\n";
        }
    }
}

int main() {
    std::cout << "===========================================\n";
    std::cout << "    MINECRAFT WORLD GENERATOR - C++\n";
    std::cout << "===========================================\n\n";
    
    // Create a world generator with a random seed
    unsigned int seed = static_cast<unsigned int>(time(nullptr));
    std::cout << "World Seed: " << seed << "\n\n";
    
    WorldGenerator generator(seed);
    
    std::cout << "Legend:\n";
    std::cout << "  ' ' = Air       '#' = Grass      '=' = Dirt\n";
    std::cout << "  'O' = Stone     '.' = Sand       '~' = Water\n";
    std::cout << "  '|' = Wood      '@' = Leaves\n";
    std::cout << "  'c' = Coal Ore  'i' = Iron Ore\n";
    std::cout << "\n";
    
    // Generate a few chunks to show variety
    std::cout << "Generating world chunks...\n\n";
    
    // Center chunk
    Chunk chunk1(0, 0);
    generator.generateChunk(chunk1);
    
    // Cross-section view (side view showing height)
    printChunkCrossSection(chunk1, CHUNK_SIZE / 2);
    
    // Top-down view at ground level
    printChunkSlice(chunk1, SEA_LEVEL);
    
    // Statistics
    analyzeChunk(chunk1);
    
    // Generate another chunk to show variety
    std::cout << "\n\n--- Generating another chunk for comparison ---\n";
    Chunk chunk2(5, 5);
    generator.generateChunk(chunk2);
    
    printChunkCrossSection(chunk2, CHUNK_SIZE / 2);
    printChunkSlice(chunk2, SEA_LEVEL);
    analyzeChunk(chunk2);
    
    std::cout << "\n\n===========================================\n";
    std::cout << "World generation complete!\n";
    std::cout << "===========================================\n";
    std::cout << "\nFeatures:\n";
    std::cout << "  ✓ Perlin noise terrain generation\n";
    std::cout << "  ✓ Multiple biomes (Plains, Forest, Desert, Snow, Ocean, Mountains)\n";
    std::cout << "  ✓ Realistic terrain with layers (grass/dirt/stone)\n";
    std::cout << "  ✓ Water generation below sea level\n";
    std::cout << "  ✓ Tree generation in forests\n";
    std::cout << "  ✓ Ore generation (coal, iron)\n";
    std::cout << "  ✓ Height-based ore distribution\n";
    std::cout << "  ✓ 3D cave systems using noise\n\n";
    
    return 0;
}
