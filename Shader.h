#ifndef SHADER_H
#define SHADER_H

#include <string>
#include <GL/glew.h>
#include <iostream>

const char* vertexShaderSource = R"(
#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec4 aColor;
layout (location = 2) in vec3 aNormal;

out vec3 FragPos;
out vec4 Color;
out vec3 Normal;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;

void main()
{
    FragPos = vec3(model * vec4(aPos, 1.0));
    Color = aColor;
    Normal = mat3(transpose(inverse(model))) * aNormal;
    gl_Position = projection * view * vec4(FragPos, 1.0);
}
)";

const char* fragmentShaderSource = R"(
#version 330 core
out vec4 FragColor;

in vec3 FragPos;
in vec4 Color;
in vec3 Normal;

uniform vec3 lightPos;
uniform vec3 viewPos;

void main()
{
    vec3 baseColor = Color.rgb;
    float alpha = Color.a;
    
    // Ambient
    float ambientStrength = 0.5;
    vec3 ambient = ambientStrength * baseColor;
    
    // Diffuse
    vec3 norm = normalize(Normal);
    vec3 lightDir = normalize(lightPos - FragPos);
    float diff = max(dot(norm, lightDir), 0.0);
    vec3 diffuse = diff * baseColor;
    
    // Specular
    float specularStrength = 0.2;
    vec3 viewDir = normalize(viewPos - FragPos);
    vec3 reflectDir = reflect(-lightDir, norm);
    float spec = pow(max(dot(viewDir, reflectDir), 0.0), 32);
    vec3 specular = specularStrength * spec * vec3(1.0, 1.0, 1.0);
    
    vec3 result = ambient + diffuse + specular;
    FragColor = vec4(result, alpha);
}
)";


class Shader {
public:
    unsigned int ID;
    
    Shader() {
        // Compile vertex shader
        unsigned int vertexShader = glCreateShader(GL_VERTEX_SHADER);
        glShaderSource(vertexShader, 1, &vertexShaderSource, NULL);
        glCompileShader(vertexShader);
        checkCompileErrors(vertexShader, "VERTEX");
        
        // Compile fragment shader
        unsigned int fragmentShader = glCreateShader(GL_FRAGMENT_SHADER);
        glShaderSource(fragmentShader, 1, &fragmentShaderSource, NULL);
        glCompileShader(fragmentShader);
        checkCompileErrors(fragmentShader, "FRAGMENT");
        
        // Link shaders
        ID = glCreateProgram();
        glAttachShader(ID, vertexShader);
        glAttachShader(ID, fragmentShader);
        glLinkProgram(ID);
        checkCompileErrors(ID, "PROGRAM");
        
        glDeleteShader(vertexShader);
        glDeleteShader(fragmentShader);
    }
    
    void use() {
        glUseProgram(ID);
    }
    
    void setMat4(const std::string &name, const float* value) const {
        glUniformMatrix4fv(glGetUniformLocation(ID, name.c_str()), 1, GL_FALSE, value);
    }
    
    void setVec3(const std::string &name, float x, float y, float z) const {
        glUniform3f(glGetUniformLocation(ID, name.c_str()), x, y, z);
    }
    
    void setBool(const std::string &name, bool value) const {
        glUniform1i(glGetUniformLocation(ID, name.c_str()), (int)value);
    }
    
    void setInt(const std::string &name, int value) const {
        glUniform1i(glGetUniformLocation(ID, name.c_str()), value);
    }
    
private:
    void checkCompileErrors(unsigned int shader, std::string type) {
        int success;
        char infoLog[1024];
        if (type != "PROGRAM") {
            glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
            if (!success) {
                glGetShaderInfoLog(shader, 1024, NULL, infoLog);
                std::cout << "ERROR::SHADER_COMPILATION_ERROR of type: " << type << "\n" << infoLog << std::endl;
            }
        } else {
            glGetProgramiv(shader, GL_LINK_STATUS, &success);
            if (!success) {
                glGetProgramInfoLog(shader, 1024, NULL, infoLog);
                std::cout << "ERROR::PROGRAM_LINKING_ERROR of type: " << type << "\n" << infoLog << std::endl;
            }
        }
    }
};

// Simple matrix operations
void multiplyMatrices(const float a[16], const float b[16], float result[16]) {
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 4; j++) {
            result[i * 4 + j] = 0;
            for (int k = 0; k < 4; k++) {
                result[i * 4 + j] += a[i * 4 + k] * b[k * 4 + j];
            }
        }
    }
}

void createIdentityMatrix(float mat[16]) {
    for (int i = 0; i < 16; i++) {
        mat[i] = (i % 5 == 0) ? 1.0f : 0.0f;
    }
}

void createTranslationMatrix(float x, float y, float z, float mat[16]) {
    createIdentityMatrix(mat);
    mat[12] = x;
    mat[13] = y;
    mat[14] = z;
}

void createPerspectiveMatrix(float fov, float aspect, float near, float far, float mat[16]) {
    float f = 1.0f / tan(fov * 0.5f * M_PI / 180.0f);
    createIdentityMatrix(mat);
    mat[0] = f / aspect;
    mat[5] = f;
    mat[10] = (far + near) / (near - far);
    mat[11] = -1.0f;
    mat[14] = (2.0f * far * near) / (near - far);
    mat[15] = 0.0f;
}

void createViewMatrix(const Camera& camera, float mat[16]) {
    Vec3 f = camera.front.normalize();
    Vec3 r = camera.right.normalize();
    Vec3 u = camera.up.normalize();
    
    createIdentityMatrix(mat);
    mat[0] = r.x;
    mat[4] = r.y;
    mat[8] = r.z;
    mat[1] = u.x;
    mat[5] = u.y;
    mat[9] = u.z;
    mat[2] = -f.x;
    mat[6] = -f.y;
    mat[10] = -f.z;
    mat[12] = -(r.x * camera.position.x + r.y * camera.position.y + r.z * camera.position.z);
    mat[13] = -(u.x * camera.position.x + u.y * camera.position.y + u.z * camera.position.z);
    mat[14] = (f.x * camera.position.x + f.y * camera.position.y + f.z * camera.position.z);
}

#endif // SHADER_H
