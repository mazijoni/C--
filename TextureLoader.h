#ifndef TEXTURE_LOADER_H
#define TEXTURE_LOADER_H

#include <iostream>

// Dummy class - textures removed, colors handled directly in MeshBuilder
class TextureAtlas {
public:
    TextureAtlas() {}
    
    bool loadFromFile(const std::string& filepath, int tilesPerRow = 10) {
        std::cout << "Textures disabled - using solid colors\n";
        return false;
    }
    
    bool loadFromIndividualFiles(const std::string& folderPath) {
        std::cout << "Textures disabled - using solid colors\n";
        return false;
    }
    
    void createProceduralAtlas() {
        std::cout << "Using solid block colors\n";
    }
    
    void bind() {}
    
    ~TextureAtlas() {}
};

#endif // TEXTURE_LOADER_H
