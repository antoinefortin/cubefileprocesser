#include "LUTProcessor.h"
#include <iostream>
#include <chrono>

int main(int argc, char* argv[]) {
    if (argc < 4) {
        std::cout << "Usage: " << argv[0] << " <input_image> <lut_cube_file> <output_image>" << std::endl;
        std::cout << "Example: " << argv[0] << " input.jpg lut.cube output.jpg" << std::endl;
        return 1;
    }
    
    std::string inputPath = argv[1];
    std::string lutPath = argv[2];
    std::string outputPath = argv[3];
    
    // Create and initialize processor
    LUTProcessor processor;
    
    std::cout << "Initializing OpenGL..." << std::endl;
    
    if (!processor.Initialize()) {
        std::cerr << "Failed to initialize OpenGL" << std::endl;
        std::cerr << "Make sure your system supports OpenGL 4.3+" << std::endl;
        return 1;
    }
    
    std::cout << "OpenGL initialized successfully" << std::endl;
    
    // Load LUT
    std::cout << "Loading LUT from: " << lutPath << std::endl;
    auto start = std::chrono::high_resolution_clock::now();
    
    if (!processor.LoadLUTFromFile(lutPath)) {
        std::cerr << "Failed to load LUT file: " << lutPath << std::endl;
        return 1;
    }
    
    std::cout << "LUT loaded successfully" << std::endl;
    
    // Optional: Set processing parameters
    // processor.SetIntensity(0.8f);  // Reduce LUT effect to 80%
    // processor.SetContrast(1.1f);   // Increase contrast slightly
    // processor.SetSaturation(1.2f); // Increase saturation
    
    // Process image
    std::cout << "Processing image: " << inputPath << std::endl;
    
    if (!processor.ProcessImage(inputPath, outputPath)) {
        std::cerr << "Failed to process image" << std::endl;
        return 1;
    }
    
    auto end = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
    
    std::cout << "Processing completed in " << duration.count() << " ms" << std::endl;
    
    // Cleanup is automatic in destructor
    return 0;
}