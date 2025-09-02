cmake_minimum_required(VERSION 3.10)
project(LUTProcessor)

set(CMAKE_CXX_STANDARD 11)

# Find packages
find_package(OpenGL REQUIRED)
find_package(GLEW REQUIRED)
find_package(glfw3 REQUIRED)
find_package(glm REQUIRED)

# Create executable
add_executable(lut_processor 
    main.cpp
    LUTProcessor.cpp
)

# Include directories
target_include_directories(lut_processor PRIVATE
    ${OPENGL_INCLUDE_DIRS}
    ${GLEW_INCLUDE_DIRS}
    ${CMAKE_CURRENT_SOURCE_DIR}  # For local headers like stb_image.h
)

# Link libraries
target_link_libraries(lut_processor
    ${OPENGL_LIBRARIES}
    GLEW::GLEW
    glfw
    glm::glm
)

# Optional: Set output directory
set_target_properties(lut_processor PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)

# Print some useful information
message(STATUS "OpenGL found: ${OPENGL_FOUND}")
message(STATUS "GLEW found: ${GLEW_FOUND}")
message(STATUS "Build type: ${CMAKE_BUILD_TYPE}")