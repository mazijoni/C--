#ifndef CAMERA_H
#define CAMERA_H

#include <cmath>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

struct Vec3 {
    float x, y, z;
    
    Vec3() : x(0), y(0), z(0) {}
    Vec3(float x, float y, float z) : x(x), y(y), z(z) {}
    
    Vec3 operator+(const Vec3& other) const {
        return Vec3(x + other.x, y + other.y, z + other.z);
    }
    
    Vec3 operator-(const Vec3& other) const {
        return Vec3(x - other.x, y - other.y, z - other.z);
    }
    
    Vec3 operator*(float scalar) const {
        return Vec3(x * scalar, y * scalar, z * scalar);
    }
    
    Vec3 normalize() const {
        float length = sqrt(x*x + y*y + z*z);
        if (length > 0) {
            return Vec3(x/length, y/length, z/length);
        }
        return Vec3(0, 0, 0);
    }
    
    Vec3 cross(const Vec3& other) const {
        return Vec3(
            y * other.z - z * other.y,
            z * other.x - x * other.z,
            x * other.y - y * other.x
        );
    }
};

class Camera {
public:
    Vec3 position;
    Vec3 front;
    Vec3 up;
    Vec3 right;
    Vec3 worldUp;
    
    float yaw;
    float pitch;
    float movementSpeed;
    float mouseSensitivity;
    float fov;
    
    Camera(Vec3 position = Vec3(0.0f, 70.0f, 0.0f),
           Vec3 up = Vec3(0.0f, 1.0f, 0.0f),
           float yaw = -90.0f,
           float pitch = 0.0f)
        : position(position),
          worldUp(up),
          yaw(yaw),
          pitch(pitch),
          movementSpeed(10.0f),
          mouseSensitivity(0.1f),
          fov(45.0f)
    {
        updateCameraVectors();
    }
    
    void processKeyboard(int direction, float deltaTime) {
        float velocity = movementSpeed * deltaTime;
        
        // 0=forward, 1=backward, 2=left, 3=right, 4=up, 5=down
        if (direction == 0) {
            position = position + front * velocity;
        }
        if (direction == 1) {
            position = position - front * velocity;
        }
        if (direction == 2) {
            position = position - right * velocity;
        }
        if (direction == 3) {
            position = position + right * velocity;
        }
        if (direction == 4) {
            position.y += velocity;
        }
        if (direction == 5) {
            position.y -= velocity;
        }
    }
    
    void processMouseMovement(float xoffset, float yoffset, bool constrainPitch = true) {
        xoffset *= mouseSensitivity;
        yoffset *= mouseSensitivity;
        
        yaw += xoffset;
        pitch += yoffset;
        
        if (constrainPitch) {
            if (pitch > 89.0f) pitch = 89.0f;
            if (pitch < -89.0f) pitch = -89.0f;
        }
        
        updateCameraVectors();
    }
    
    void processMouseScroll(float yoffset) {
        fov -= yoffset;
        if (fov < 1.0f) fov = 1.0f;
        if (fov > 90.0f) fov = 90.0f;
    }
    
private:
    void updateCameraVectors() {
        Vec3 frontTemp;
        frontTemp.x = cos(yaw * M_PI / 180.0f) * cos(pitch * M_PI / 180.0f);
        frontTemp.y = sin(pitch * M_PI / 180.0f);
        frontTemp.z = sin(yaw * M_PI / 180.0f) * cos(pitch * M_PI / 180.0f);
        front = frontTemp.normalize();
        
        right = front.cross(worldUp).normalize();
        up = right.cross(front).normalize();
    }
};

#endif // CAMERA_H
