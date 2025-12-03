#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <iostream>
#include <vector>
#include <map>
#include <set>
#include <ctime>

#include "World.h"
#include "WorldGenerator.h"
#include "Camera.h"
#include "Shader.h"
#include "MeshBuilder.h"
#include "TextureLoader.h"
#include "ChunkLoadingSystem.h"

// Window settings
const unsigned int SCR_WIDTH = 1280;
const unsigned int SCR_HEIGHT = 720;

// Camera
Camera camera(Vec3(8.0f, 75.0f, 8.0f));
float lastX = SCR_WIDTH / 2.0f;
float lastY = SCR_HEIGHT / 2.0f;
bool firstMouse = true;

// Timing
float deltaTime = 0.0f;
float lastFrame = 0.0f;

// Input
bool keys[1024] = {false};
bool playerMode = false;
bool f3Pressed = false;

// Player physics
float playerVelocityY = 0.0f;
bool isOnGround = false;
bool isInWater = false;
const float GRAVITY = -20.0f;
const float WATER_GRAVITY = -14.0f;  // Slower sinking in water
const float SWIM_UP_SPEED = 4.0f;
const float WATER_DRAG = 0.8f;  // Slow down movement in water
const float JUMP_VELOCITY = 8.0f;
const float PLAYER_HEIGHT = 1.8f;
const float PLAYER_EYE_HEIGHT = 1.62f;

// Mouse callback
void mouse_callback(GLFWwindow* window, double xpos, double ypos) {
    if (firstMouse) {
        lastX = xpos;
        lastY = ypos;
        firstMouse = false;
    }

    float xoffset = xpos - lastX;
    float yoffset = lastY - ypos; // Reversed since y-coordinates go from bottom to top

    lastX = xpos;
    lastY = ypos;

    camera.processMouseMovement(xoffset, yoffset);
}

// Scroll callback
void scroll_callback(GLFWwindow* window, double xoffset, double yoffset) {
    camera.processMouseScroll(yoffset);
}

// Key callback
void key_callback(GLFWwindow* window, int key, int scancode, int action, int mods) {
    if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS)
        glfwSetWindowShouldClose(window, true);
    
    // F3 to toggle player mode
    if (key == GLFW_KEY_F3 && action == GLFW_PRESS && !f3Pressed) {
        playerMode = !playerMode;
        f3Pressed = true;
        std::cout << (playerMode ? "Player Mode: ON (walking with gravity)" : "Player Mode: OFF (free camera)") << std::endl;
    }
    if (key == GLFW_KEY_F3 && action == GLFW_RELEASE) {
        f3Pressed = false;
    }
    
    if (key >= 0 && key < 1024) {
        if (action == GLFW_PRESS)
            keys[key] = true;
        else if (action == GLFW_RELEASE)
            keys[key] = false;
    }
}

// Check if position is water block
bool isWaterBlock(const std::vector<Chunk*>& chunks, float x, float y, float z) {
    int blockX = static_cast<int>(floor(x));
    int blockY = static_cast<int>(floor(y));
    int blockZ = static_cast<int>(floor(z));
    
    if (blockY < 0 || blockY >= WORLD_HEIGHT) return false;
    
    int chunkX = blockX >= 0 ? blockX / CHUNK_SIZE : (blockX + 1) / CHUNK_SIZE - 1;
    int chunkZ = blockZ >= 0 ? blockZ / CHUNK_SIZE : (blockZ + 1) / CHUNK_SIZE - 1;
    int localX = blockX - chunkX * CHUNK_SIZE;
    int localZ = blockZ - chunkZ * CHUNK_SIZE;
    
    for (const auto* chunk : chunks) {
        if (chunk->chunkX == chunkX && chunk->chunkZ == chunkZ) {
            BlockType block = chunk->getBlock(localX, blockY, localZ);
            return block == BlockType::WATER;
        }
    }
    return false;
}

// Check if position is solid block
bool isSolidBlock(const std::vector<Chunk*>& chunks, float x, float y, float z) {
    int blockX = static_cast<int>(floor(x));
    int blockY = static_cast<int>(floor(y));
    int blockZ = static_cast<int>(floor(z));
    
    if (blockY < 0 || blockY >= WORLD_HEIGHT) return false;
    
    int chunkX = blockX >= 0 ? blockX / CHUNK_SIZE : (blockX + 1) / CHUNK_SIZE - 1;
    int chunkZ = blockZ >= 0 ? blockZ / CHUNK_SIZE : (blockZ + 1) / CHUNK_SIZE - 1;
    int localX = blockX - chunkX * CHUNK_SIZE;
    int localZ = blockZ - chunkZ * CHUNK_SIZE;
    
    for (const auto* chunk : chunks) {
        if (chunk->chunkX == chunkX && chunk->chunkZ == chunkZ) {
            BlockType block = chunk->getBlock(localX, blockY, localZ);
            return block != BlockType::AIR && block != BlockType::WATER;
        }
    }
    return false;
}

// Process input
void processInput(GLFWwindow* window, const std::vector<Chunk*>& chunks) {
    if (playerMode) {
        // Player mode - walking with gravity
        float walkSpeed = 4.3f; // walking speed
        if (keys[GLFW_KEY_LEFT_CONTROL])
            walkSpeed = 8.0f; // Sprint speed
        
        float velocity = walkSpeed * deltaTime;
        Vec3 newPos = camera.position;
        
        // Calculate movement on horizontal plane only
        Vec3 forward = camera.front;
        forward.y = 0;
        forward = forward.normalize();
        Vec3 right = camera.right;
        right.y = 0;
        right = right.normalize();
        
        // Movement input
        if (keys[GLFW_KEY_W])
            newPos = newPos + forward * velocity;
        if (keys[GLFW_KEY_S])
            newPos = newPos - forward * velocity;
        if (keys[GLFW_KEY_A])
            newPos = newPos - right * velocity;
        if (keys[GLFW_KEY_D])
            newPos = newPos + right * velocity;
        
        // Collision detection - check if new position is valid
        bool canMove = true;
        // Check feet and head positions
        if (isSolidBlock(chunks, newPos.x, newPos.y - PLAYER_EYE_HEIGHT, newPos.z) ||
            isSolidBlock(chunks, newPos.x, newPos.y - PLAYER_EYE_HEIGHT + PLAYER_HEIGHT, newPos.z)) {
            canMove = false;
        }
        
        if (canMove) {
            camera.position.x = newPos.x;
            camera.position.z = newPos.z;
        }
        
        // Check if player is in water (check bottom half of player - waist level)
        float waistY = camera.position.y - PLAYER_EYE_HEIGHT / 2.0f; // Roughly waist/chest level
        isInWater = isWaterBlock(chunks, camera.position.x, waistY, camera.position.z);
        
        // Apply gravity (less in water)
        if (isInWater) {
            playerVelocityY += WATER_GRAVITY * deltaTime;
            // Apply water drag
            playerVelocityY *= WATER_DRAG;
        } else {
            playerVelocityY += GRAVITY * deltaTime;
        }
        float newY = camera.position.y + playerVelocityY * deltaTime;
        float feetY = newY - PLAYER_EYE_HEIGHT;
        
        // Check ground collision - check the block at feet position
        int groundBlockY = static_cast<int>(floor(feetY));
        if (isSolidBlock(chunks, camera.position.x, groundBlockY, camera.position.z)) {
            // Hit ground
            isOnGround = true;
            playerVelocityY = 0;
            // Position player standing on top of the block
            camera.position.y = (groundBlockY + 1.0f) + PLAYER_EYE_HEIGHT;
        } else {
            // Still falling or jumping
            isOnGround = false;
            camera.position.y = newY;
            
            // Check head collision while jumping
            float headY = newY + (PLAYER_HEIGHT - PLAYER_EYE_HEIGHT);
            int headBlockY = static_cast<int>(floor(headY));
            if (playerVelocityY > 0 && isSolidBlock(chunks, camera.position.x, headBlockY, camera.position.z)) {
                playerVelocityY = 0; // Stop upward movement when hitting ceiling
            }
        }
        
        // Jump or swim up
        if (keys[GLFW_KEY_SPACE]) {
            if (isInWater) {
                // Swimming up in water - strong upward push to allow jumping out
                playerVelocityY = SWIM_UP_SPEED;
            } else if (isOnGround) {
                // Jump on ground
                playerVelocityY = JUMP_VELOCITY;
                isOnGround = false;
            }
        }
        
        // Allow jumping out of water when near surface
        // Check if feet are near water surface (can stand on edge/shallow water)
        float currentFeetY = camera.position.y - PLAYER_EYE_HEIGHT;
        bool feetInWater = isWaterBlock(chunks, camera.position.x, currentFeetY, camera.position.z);
        if (feetInWater && !isInWater && keys[GLFW_KEY_SPACE]) {
            // Player's feet in water but upper body is out - allow jump
            playerVelocityY = JUMP_VELOCITY;
        }
        
    } else {
        // Free camera mode
        if (keys[GLFW_KEY_W])
            camera.processKeyboard(0, deltaTime); // Forward
        if (keys[GLFW_KEY_S])
            camera.processKeyboard(1, deltaTime); // Backward
        if (keys[GLFW_KEY_A])
            camera.processKeyboard(2, deltaTime); // Left
        if (keys[GLFW_KEY_D])
            camera.processKeyboard(3, deltaTime); // Right
        if (keys[GLFW_KEY_SPACE])
            camera.processKeyboard(4, deltaTime); // Up
        if (keys[GLFW_KEY_LEFT_SHIFT])
            camera.processKeyboard(5, deltaTime); // Down
        
        // Speed adjustment
        if (keys[GLFW_KEY_LEFT_CONTROL])
            camera.movementSpeed = 50.0f;
        else
            camera.movementSpeed = 10.0f;
    }
}

int main() {
    // Initialize GLFW
    if (!glfwInit()) {
        std::cerr << "Failed to initialize GLFW" << std::endl;
        return -1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_SAMPLES, 4); // 4x MSAA

    // Create window
    GLFWwindow* window = glfwCreateWindow(SCR_WIDTH, SCR_HEIGHT, "Minecraft World Generator - 3D View", NULL, NULL);
    if (window == NULL) {
        std::cerr << "Failed to create GLFW window" << std::endl;
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);
    glfwSetCursorPosCallback(window, mouse_callback);
    glfwSetScrollCallback(window, scroll_callback);
    glfwSetKeyCallback(window, key_callback);

    // Capture mouse
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

    // Initialize GLEW
    glewExperimental = GL_TRUE;
    if (glewInit() != GLEW_OK) {
        std::cerr << "Failed to initialize GLEW" << std::endl;
        return -1;
    }

    // Configure OpenGL
    glViewport(0, 0, SCR_WIDTH, SCR_HEIGHT);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glEnable(GL_MULTISAMPLE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    std::cout << "===========================================\n";
    std::cout << "  MINECRAFT WORLD - 3D VIEWPORT\n";
    std::cout << "===========================================\n";
    std::cout << "Controls:\n";
    std::cout << "  WASD      - Move\n";
    std::cout << "  Space     - Jump (player) / Move up (free)\n";
    std::cout << "  Shift     - Move down (free camera only)\n";
    std::cout << "  Ctrl      - Sprint/Speed boost\n";
    std::cout << "  Mouse     - Look around\n";
    std::cout << "  Scroll    - Zoom\n";
    std::cout << "  F3        - Toggle Player Mode\n";
    std::cout << "  ESC       - Exit\n";
    std::cout << "===========================================\n\n";

    // No textures - using solid colors
    std::cout << "Using solid block colors (textures disabled)\n\n";

    // Initialize async chunk loading system
    unsigned int seed = static_cast<unsigned int>(time(nullptr));
    std::cout << "Initializing async chunk loading system with seed: " << seed << "\n";
    
    ChunkLoadingSystem loadingSystem(seed, 4); // 4 worker threads
    
    // Track loaded chunks using a map (now stores ChunkData instead of Chunk)
    std::map<std::pair<int, int>, ChunkData*> chunkMap;
    int renderDistance = 4; // Increased render distance since loading is async
    int preloadRadius = 5;  // Load chunks slightly beyond render distance
    int lastPlayerChunkX = -9999;
    int lastPlayerChunkZ = -9999;
    
    // Calculate which chunk the camera starts in
    int playerChunkX = (int)floor(camera.position.x / CHUNK_SIZE);
    int playerChunkZ = (int)floor(camera.position.z / CHUNK_SIZE);
    
    std::cout << "Queueing initial chunks (render distance: " << renderDistance << ", preload: " << preloadRadius << ")...\n";
    
    // Queue initial chunks in spiral order (closest first)
    auto spiralPositions = generateSpiralOrder(playerChunkX, playerChunkZ, preloadRadius);
    for (const auto& pos : spiralPositions) {
        loadingSystem.requestChunk(pos.first, pos.second, playerChunkX, playerChunkZ);
    }
    
    loadingSystem.setPlayerChunk(playerChunkX, playerChunkZ);
    lastPlayerChunkX = playerChunkX;
    lastPlayerChunkZ = playerChunkZ;
    
    std::cout << "Queued " << spiralPositions.size() << " chunks for async generation\n";
    std::cout << "Chunks will load progressively in the background...\n";

    // Create shader
    Shader shader;

    std::cout << "\n3D viewport ready! Chunks loading asynchronously...\n\n";

    // Build chunkList for collision detection (updated each frame)
    std::vector<Chunk*> chunkList;
    
    // Render loop
    while (!glfwWindowShouldClose(window)) {
        // Per-frame time logic
        float currentFrame = glfwGetTime();
        deltaTime = currentFrame - lastFrame;
        lastFrame = currentFrame;
        
        // Update chunk list for collision detection
        chunkList.clear();
        for (auto& pair : chunkMap) {
            if (pair.second->chunk) {
                chunkList.push_back(pair.second->chunk);
            }
        }

        // Input
        processInput(window, chunkList);

        // Update async loading system (throttled GPU uploads)
        loadingSystem.update(chunkMap, chunkList);

        // Check if player moved to a new chunk
        static int frameCounter = 0;
        frameCounter++;
        
        if (frameCounter % 10 == 0) { // Check every 10 frames
            playerChunkX = (int)floor(camera.position.x / CHUNK_SIZE);
            playerChunkZ = (int)floor(camera.position.z / CHUNK_SIZE);
            
            if (playerChunkX != lastPlayerChunkX || playerChunkZ != lastPlayerChunkZ) {
                // Player moved - update loading system priority
                loadingSystem.setPlayerChunk(playerChunkX, playerChunkZ);
                
                // Queue new chunks in spiral order
                auto newPositions = generateSpiralOrder(playerChunkX, playerChunkZ, preloadRadius);
                for (const auto& pos : newPositions) {
                    // Only request if not already loaded or queued
                    if (chunkMap.find({pos.first, pos.second}) == chunkMap.end()) {
                        loadingSystem.requestChunk(pos.first, pos.second, playerChunkX, playerChunkZ);
                    }
                }
                
                // Remove chunks that are too far away (beyond unload distance)
                int unloadDistance = renderDistance + 2;
                auto it = chunkMap.begin();
                while (it != chunkMap.end()) {
                    int dx = it->first.first - playerChunkX;
                    int dz = it->first.second - playerChunkZ;
                    int distSq = dx * dx + dz * dz;
                    
                    if (distSq > unloadDistance * unloadDistance) {
                        delete it->second;
                        it = chunkMap.erase(it);
                    } else {
                        ++it;
                    }
                }
                
                lastPlayerChunkX = playerChunkX;
                lastPlayerChunkZ = playerChunkZ;
            }
        }

        // Render
        glClearColor(0.53f, 0.81f, 0.92f, 1.0f); // Sky blue
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        // Use shader
        shader.use();

        // Set lighting uniforms
        Vec3 lightPos(100.0f, 150.0f, 100.0f);
        shader.setVec3("lightPos", lightPos.x, lightPos.y, lightPos.z);
        shader.setVec3("viewPos", camera.position.x, camera.position.y, camera.position.z);

        // Create matrices
        float model[16], view[16], projection[16];
        createIdentityMatrix(model);
        createViewMatrix(camera, view);
        createPerspectiveMatrix(camera.fov, (float)SCR_WIDTH / (float)SCR_HEIGHT, 0.1f, 1000.0f, projection);

        shader.setMat4("model", model);
        shader.setMat4("view", view);
        shader.setMat4("projection", projection);

        // Render all loaded chunks
        for (auto& pair : chunkMap) {
            ChunkData* data = pair.second;
            if (data->hasGPUMesh) {
                // Render solid blocks
                if (data->indexCount > 0) {
                    glBindVertexArray(data->VAO);
                    glDrawElements(GL_TRIANGLES, data->indexCount, GL_UNSIGNED_INT, 0);
                }
                
                // Render water (transparent)
                if (data->waterIndexCount > 0) {
                    glBindVertexArray(data->waterVAO);
                    glDrawElements(GL_TRIANGLES, data->waterIndexCount, GL_UNSIGNED_INT, 0);
                }
            }
        }
        glBindVertexArray(0);
        
        // Display coordinates and loading stats in window title (update every 30 frames)
        static int titleUpdateCounter = 0;
        titleUpdateCounter++;
        if (titleUpdateCounter >= 30) {
            titleUpdateCounter = 0;
            char title[256];
            int loadedChunks = chunkMap.size();
            int pendingJobs = loadingSystem.getPendingJobCount();
            int readyMeshes = loadingSystem.getReadyMeshCount();
            snprintf(title, sizeof(title), 
                     "Minecraft World - Pos: X:%.1f Y:%.1f Z:%.1f | Mode: %s | Chunks: %d | Jobs: %d | Ready: %d", 
                     camera.position.x, camera.position.y, camera.position.z,
                     playerMode ? "Player" : "Free Camera", loadedChunks, pendingJobs, readyMeshes);
            glfwSetWindowTitle(window, title);
        }

        // Swap buffers and poll events
        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    // Cleanup
    for (auto& pair : chunkMap) {
        delete pair.second;
    }

    glfwTerminate();
    return 0;
}
