#include "LUTProcessor.h"
#include <iostream>
#include <fstream>
#include <sstream>
#include <algorithm>

// stb_image implementation should only be in one compilation unit
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

// Compute shader source code
const char* computeShaderSource = R"(
#version 430 core

layout(local_size_x = 16, local_size_y = 16, local_size_z = 1) in;

// Input and output images
layout(rgba8, binding = 0) readonly uniform image2D inputImage;
layout(rgba8, binding = 1) writeonly uniform image2D outputImage;

// 3D LUT texture
uniform sampler3D lutTexture;
uniform int lutSize;

// Optional parameters
uniform float intensity = 1.0;
uniform vec3 colorBalance = vec3(1.0, 1.0, 1.0);
uniform float contrast = 1.0;
uniform float brightness = 0.0;
uniform float saturation = 1.0;

// Helper function for saturation adjustment
vec3 rgb2hsv(vec3 c) {
    vec4 K = vec4(0.0, -1.0 / 3.0, 2.0 / 3.0, -1.0);
    vec4 p = mix(vec4(c.bg, K.wz), vec4(c.gb, K.xy), step(c.b, c.g));
    vec4 q = mix(vec4(p.xyw, c.r), vec4(c.r, p.yzx), step(p.x, c.r));
    
    float d = q.x - min(q.w, q.y);
    float e = 1.0e-10;
    return vec3(abs(q.z + (q.w - q.y) / (6.0 * d + e)), d / (q.x + e), q.x);
}

vec3 hsv2rgb(vec3 c) {
    vec4 K = vec4(1.0, 2.0 / 3.0, 1.0 / 3.0, 3.0);
    vec3 p = abs(fract(c.xxx + K.xyz) * 6.0 - K.www);
    return c.z * mix(K.xxx, clamp(p - K.xxx, 0.0, 1.0), c.y);
}

void main() {
    ivec2 pixelCoords = ivec2(gl_GlobalInvocationID.xy);
    ivec2 imageSize = imageSize(inputImage);
    
    // Boundary check
    if (pixelCoords.x >= imageSize.x || pixelCoords.y >= imageSize.y) {
        return;
    }
    
    // Read input pixel
    vec4 pixel = imageLoad(inputImage, pixelCoords);
    vec3 color = pixel.rgb;
    
    // Pre-processing: brightness and contrast
    color = (color - 0.5) * contrast + 0.5 + brightness;
    
    // Apply color balance
    color *= colorBalance;
    
    // Saturation adjustment
    if (saturation != 1.0) {
        vec3 hsv = rgb2hsv(color);
        hsv.y *= saturation;
        color = hsv2rgb(hsv);
    }
    
    // Clamp before LUT application
    color = clamp(color, 0.0, 1.0);
    
    // Apply LUT with hardware trilinear interpolation
    // Scale to LUT coordinate space [0, 1] -> [0.5/size, 1-0.5/size]
    float scale = float(lutSize - 1) / float(lutSize);
    float offset = 0.5 / float(lutSize);
    vec3 lutCoords = color * scale + offset;
    
    // Sample the 3D LUT texture (hardware does trilinear interpolation)
    vec3 lutColor = texture(lutTexture, lutCoords).rgb;
    
    // Blend between original and LUT-processed color based on intensity
    vec3 finalColor = mix(color, lutColor, intensity);
    
    // Final clamp
    finalColor = clamp(finalColor, 0.0, 1.0);
    
    // Write output
    imageStore(outputImage, pixelCoords, vec4(finalColor, pixel.a));
}
)";

LUTProcessor::LUTProcessor() 
    : window(nullptr), computeProgram(0), lutTexture3D(0), 
      inputTexture(0), outputTexture(0), lutSize(0) {
}

LUTProcessor::~LUTProcessor() {
    Cleanup();
}

bool LUTProcessor::Initialize(int windowWidth, int windowHeight) {
    // Initialize GLFW
    if (!glfwInit()) {
        std::cerr << "Failed to initialize GLFW" << std::endl;
        return false;
    }
    
    // Configure GLFW for compute shaders (OpenGL 4.3+)
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE); // Hidden window for compute
    
    // Create window
    window = glfwCreateWindow(windowWidth, windowHeight, "LUT Processor", NULL, NULL);
    if (!window) {
        std::cerr << "Failed to create GLFW window" << std::endl;
        glfwTerminate();
        return false;
    }
    
    glfwMakeContextCurrent(window);
    
    // Initialize GLEW
    glewExperimental = GL_TRUE; // Needed for core profile
    if (glewInit() != GLEW_OK) {
        std::cerr << "Failed to initialize GLEW" << std::endl;
        return false;
    }
    
    // Check for compute shader support
    if (!GLEW_ARB_compute_shader) {
        std::cerr << "Compute shaders not supported" << std::endl;
        return false;
    }
    
    // Clear any GL errors from initialization
    while (glGetError() != GL_NO_ERROR);
    
    // Create compute shader program
    computeProgram = CreateComputeProgram(computeShaderSource);
    if (computeProgram == 0) {
        std::cerr << "Failed to create compute program" << std::endl;
        return false;
    }
    
    std::cout << "OpenGL Version: " << glGetString(GL_VERSION) << std::endl;
    std::cout << "GLSL Version: " << glGetString(GL_SHADING_LANGUAGE_VERSION) << std::endl;
    
    return true;
}

GLuint LUTProcessor::CompileShader(const std::string& source, GLenum shaderType) {
    GLuint shader = glCreateShader(shaderType);
    const char* src = source.c_str();
    glShaderSource(shader, 1, &src, nullptr);
    glCompileShader(shader);
    
    // Check compilation status
    GLint success;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (!success) {
        char infoLog[512];
        glGetShaderInfoLog(shader, 512, nullptr, infoLog);
        std::cerr << "Shader compilation failed: " << infoLog << std::endl;
        glDeleteShader(shader);
        return 0;
    }
    
    return shader;
}

GLuint LUTProcessor::CreateComputeProgram(const std::string& computeSource) {
    GLuint computeShader = CompileShader(computeSource, GL_COMPUTE_SHADER);
    if (computeShader == 0) return 0;
    
    GLuint program = glCreateProgram();
    glAttachShader(program, computeShader);
    glLinkProgram(program);
    
    // Check linking status
    GLint success;
    glGetProgramiv(program, GL_LINK_STATUS, &success);
    if (!success) {
        char infoLog[512];
        glGetProgramInfoLog(program, 512, nullptr, infoLog);
        std::cerr << "Program linking failed: " << infoLog << std::endl;
        glDeleteProgram(program);
        glDeleteShader(computeShader);
        return 0;
    }
    
    glDeleteShader(computeShader);
    return program;
}

std::vector<glm::vec3> LUTProcessor::ParseCubeFile(const std::string& filePath, int& outLutSize) {
    std::vector<glm::vec3> lut;
    std::ifstream file(filePath);
    
    if (!file.is_open()) {
        std::cerr << "Failed to open cube file: " << filePath << std::endl;
        return lut;
    }
    
    std::string line;
    outLutSize = 0;
    
    while (std::getline(file, line)) {
        // Skip empty lines and comments
        if (line.empty() || line[0] == '#') continue;
        
        // Parse LUT size
        if (line.find("LUT_3D_SIZE") != std::string::npos) {
            std::istringstream iss(line);
            std::string dummy;
            iss >> dummy >> outLutSize;
            continue;
        }
        
        // Skip other metadata
        if (line.find("DOMAIN_MIN") != std::string::npos ||
            line.find("DOMAIN_MAX") != std::string::npos ||
            line.find("TITLE") != std::string::npos) {
            continue;
        }
        
        // Parse RGB values
        std::istringstream iss(line);
        float r, g, b;
        if (iss >> r >> g >> b) {
            lut.push_back(glm::vec3(r, g, b));
        }
    }
    
    file.close();
    
    // Verify LUT size
    int expectedEntries = outLutSize * outLutSize * outLutSize;
    if (lut.size() != expectedEntries) {
        std::cerr << "LUT size mismatch. Expected " << expectedEntries 
                  << " but got " << lut.size() << std::endl;
        lut.clear();
        outLutSize = 0;
    }
    
    return lut;
}

bool LUTProcessor::LoadLUTFromFile(const std::string& cubePath) {
    lutData = ParseCubeFile(cubePath, lutSize);
    
    if (lutData.empty() || lutSize == 0) {
        std::cerr << "Failed to parse cube file" << std::endl;
        return false;
    }
    
    std::cout << "Loaded LUT with size " << lutSize << " (" << lutData.size() << " entries)" << std::endl;
    
    Create3DLUTTexture();
    return true;
}

bool LUTProcessor::LoadLUTFromMemory(const std::vector<glm::vec3>& data, int size) {
    lutData = data;
    lutSize = size;
    
    if (lutData.size() != size * size * size) {
        std::cerr << "Invalid LUT data size" << std::endl;
        return false;
    }
    
    Create3DLUTTexture();
    return true;
}

void LUTProcessor::Create3DLUTTexture() {
    // Delete old texture if exists
    if (lutTexture3D != 0) {
        glDeleteTextures(1, &lutTexture3D);
    }
    
    // Create 3D texture
    glGenTextures(1, &lutTexture3D);
    glBindTexture(GL_TEXTURE_3D, lutTexture3D);
    
    // Upload LUT data as 3D texture
    glTexImage3D(GL_TEXTURE_3D, 0, GL_RGB32F, 
                 lutSize, lutSize, lutSize, 
                 0, GL_RGB, GL_FLOAT, lutData.data());
    
    // Set texture parameters for trilinear interpolation
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
    
    glBindTexture(GL_TEXTURE_3D, 0);
}

void LUTProcessor::CreateImageTextures(int width, int height) {
    // Delete old textures if they exist
    if (inputTexture != 0) glDeleteTextures(1, &inputTexture);
    if (outputTexture != 0) glDeleteTextures(1, &outputTexture);
    
    // Create input texture
    glGenTextures(1, &inputTexture);
    glBindTexture(GL_TEXTURE_2D, inputTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    
    // Create output texture
    glGenTextures(1, &outputTexture);
    glBindTexture(GL_TEXTURE_2D, outputTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    
    glBindTexture(GL_TEXTURE_2D, 0);
}

bool LUTProcessor::ProcessImage(const std::string& inputPath, const std::string& outputPath) {
    // Load image using stb_image
    int width, height, channels;
    unsigned char* inputData = stbi_load(inputPath.c_str(), &width, &height, &channels, 4);
    
    if (!inputData) {
        std::cerr << "Failed to load image: " << inputPath << std::endl;
        return false;
    }
    
    std::cout << "Loaded image: " << width << "x" << height << " (" << channels << " channels)" << std::endl;
    
    // Allocate output buffer
    unsigned char* outputData = new unsigned char[width * height * 4];
    
    // Process the image
    bool success = ProcessImageData(inputData, outputData, width, height, 4);
    
    if (success) {
        // Save output image
        if (stbi_write_png(outputPath.c_str(), width, height, 4, outputData, width * 4)) {
            std::cout << "Processed image saved to: " << outputPath << std::endl;
        } else {
            std::cerr << "Failed to save output image" << std::endl;
            success = false;
        }
    }
    
    // Cleanup
    stbi_image_free(inputData);
    delete[] outputData;
    
    return success;
}

bool LUTProcessor::ProcessImageData(unsigned char* inputData, unsigned char* outputData,
                                   int width, int height, int channels) {
    if (!computeProgram || !lutTexture3D) {
        std::cerr << "Shader program or LUT not initialized" << std::endl;
        return false;
    }
    
    // Create textures for this image size
    CreateImageTextures(width, height);
    
    // Upload input image data
    glBindTexture(GL_TEXTURE_2D, inputTexture);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, inputData);
    
    // Use compute shader program
    glUseProgram(computeProgram);
    
    // Set uniforms - using default values since we don't have member variables for these
    glUniform1i(glGetUniformLocation(computeProgram, "lutSize"), lutSize);
    glUniform1f(glGetUniformLocation(computeProgram, "intensity"), 1.0f);
    glUniform3f(glGetUniformLocation(computeProgram, "colorBalance"), 1.0f, 1.0f, 1.0f);
    glUniform1f(glGetUniformLocation(computeProgram, "contrast"), 1.0f);
    glUniform1f(glGetUniformLocation(computeProgram, "brightness"), 0.0f);
    glUniform1f(glGetUniformLocation(computeProgram, "saturation"), 1.0f);
    
    // Bind textures
    glBindImageTexture(0, inputTexture, 0, GL_FALSE, 0, GL_READ_ONLY, GL_RGBA8);
    glBindImageTexture(1, outputTexture, 0, GL_FALSE, 0, GL_WRITE_ONLY, GL_RGBA8);
    
    // Bind 3D LUT texture
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_3D, lutTexture3D);
    glUniform1i(glGetUniformLocation(computeProgram, "lutTexture"), 0);
    
    // Dispatch compute shader
    int workGroupsX = (width + 15) / 16;
    int workGroupsY = (height + 15) / 16;
    glDispatchCompute(workGroupsX, workGroupsY, 1);
    
    // Wait for compute shader to finish
    glMemoryBarrier(GL_SHADER_IMAGE_ACCESS_BARRIER_BIT);
    
    // Read back the processed image
    glBindTexture(GL_TEXTURE_2D, outputTexture);
    glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, outputData);
    
    return true;
}

void LUTProcessor::Cleanup() {
    if (lutTexture3D != 0) {
        glDeleteTextures(1, &lutTexture3D);
        lutTexture3D = 0;
    }
    
    if (inputTexture != 0) {
        glDeleteTextures(1, &inputTexture);
        inputTexture = 0;
    }
    
    if (outputTexture != 0) {
        glDeleteTextures(1, &outputTexture);
        outputTexture = 0;
    }
    
    if (computeProgram != 0) {
        glDeleteProgram(computeProgram);
        computeProgram = 0;
    }
    
    if (window) {
        glfwDestroyWindow(window);
        window = nullptr;
    }
    
    glfwTerminate();
}