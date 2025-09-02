#ifndef LUT_PROCESSOR_H
#define LUT_PROCESSOR_H

#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <string>
#include <vector>
#include <memory>

class LUTProcessor {
public:
    LUTProcessor();
    ~LUTProcessor();
    
    // Initialize OpenGL context
    bool Initialize(int windowWidth = 1, int windowHeight = 1);
    
    // Load LUT from .cube file
    bool LoadLUTFromFile(const std::string& cubePath);
    
    // Load LUT from memory
    bool LoadLUTFromMemory(const std::vector<glm::vec3>& lutData, int lutSize);
    
    // Process image with LUT
    bool ProcessImage(const std::string& inputPath, const std::string& outputPath);
    bool ProcessImageData(unsigned char* inputData, unsigned char* outputData, 
                         int width, int height, int channels);
    
    // Cleanup
    void Cleanup();

private:
    GLFWwindow* window;
    GLuint computeProgram;
    GLuint lutTexture3D;
    GLuint inputTexture;
    GLuint outputTexture;
    
    int lutSize;
    std::vector<glm::vec3> lutData;
    
    // Shader compilation
    GLuint CompileShader(const std::string& source, GLenum shaderType);
    GLuint CreateComputeProgram(const std::string& computeSource);
    
    // Texture creation
    void Create3DLUTTexture();
    void CreateImageTextures(int width, int height);
    
    // Helper functions
    std::vector<glm::vec3> ParseCubeFile(const std::string& filePath, int& outLutSize);
};

#endif // LUT_PROCESSOR_H