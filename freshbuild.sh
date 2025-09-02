
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m'

SCRIPT_DIR="$( cd "$( dirname "${BASH_SOURCE[0]}" )" && pwd )"
cd "$SCRIPT_DIR"

if [ -d "build" ]; then
    rm -rf build
else
    echo "clean"
fi
rm -f lut_processor
rm -f *.o

REQUIRED_FILES=(
    "CMakeLists.txt"
    "LUTProcessor.h"
    "LUTProcessor.cpp"
    "main.cpp"
)


if [ ! -f "stb_image.h" ] || [ ! -f "stb_image_write.h" ]; then
    wget -q https://raw.githubusercontent.com/nothings/stb/master/stb_image.h -O stb_image.h    
    wget -q https://raw.githubusercontent.com/nothings/stb/master/stb_image_write.h -O stb_image_write.h
else
    echo -e "${GREEN}✓ STB headers found${NC}"
fi

MISSING_DEPS=0

# Check for cmake
if command -v cmake &> /dev/null; then
    echo -e "${GREEN}✓ CMake found: $(cmake --version | head -n1)${NC}"
else
    echo -e "${RED}✗ CMake not found${NC}"
    MISSING_DEPS=$((MISSING_DEPS + 1))
fi

# Check for make
if command -v make &> /dev/null; then
    echo -e "${GREEN}✓ Make found${NC}"
else
    echo -e "${RED}✗ Make not found${NC}"
    MISSING_DEPS=$((MISSING_DEPS + 1))
fi

# Check for g++
if command -v g++ &> /dev/null; then
    echo -e "${GREEN}✓ g++ found: $(g++ --version | head -n1)${NC}"
else
    echo -e "${RED}✗ g++ not found${NC}"
    MISSING_DEPS=$((MISSING_DEPS + 1))
fi

# Check for OpenGL libraries
if pkg-config --exists gl 2>/dev/null; then
    echo -e "${GREEN}✓ OpenGL found${NC}"
else
    echo -e "${YELLOW}⚠ OpenGL might not be installed (pkg-config check failed)${NC}"
fi

# Check for GLEW
if pkg-config --exists glew 2>/dev/null; then
    echo -e "${GREEN}✓ GLEW found${NC}"
else
    echo -e "${YELLOW}⚠ GLEW might not be installed (pkg-config check failed)${NC}"
fi

# Check for GLFW
if pkg-config --exists glfw3 2>/dev/null; then
    echo -e "${GREEN}✓ GLFW3 found${NC}"
else
    echo -e "${YELLOW}⚠ GLFW3 might not be installed (pkg-config check failed)${NC}"
fi

if [ $MISSING_DEPS -ne 0 ]; then
    echo ""
    echo -e "${RED}Error: Missing required build tools.${NC}"
    echo "Install missing dependencies with:"
    echo "  sudo apt-get update"
    echo "  sudo apt-get install cmake build-essential libglew-dev libglfw3-dev libglm-dev"
    exit 1
fi

# Step 5: Create build directory
echo ""
echo -e "${YELLOW}Step 5: Creating build directory...${NC}"
mkdir -p build
cd build
echo -e "${GREEN}✓ Created build directory${NC}"

# Step 6: Run CMake
echo ""
echo -e "${YELLOW}Step 6: Running CMake...${NC}"
cmake .. -DCMAKE_BUILD_TYPE=Release

if [ $? -ne 0 ]; then
    echo -e "${RED}✗ CMake configuration failed${NC}"
    exit 1
fi
echo -e "${GREEN}✓ CMake configuration successful${NC}"

# Step 7: Compile
echo ""
echo -e "${YELLOW}Step 7: Compiling...${NC}"
make -j$(nproc)

if [ $? -ne 0 ]; then
    echo -e "${RED}✗ Compilation failed${NC}"
    exit 1
fi

# Step 8: Check if executable was created
echo ""
echo -e "${YELLOW}Step 8: Verifying build...${NC}"

EXECUTABLE=""
if [ -f "bin/lut_processor" ]; then
    EXECUTABLE="bin/lut_processor"
elif [ -f "lut_processor" ]; then
    EXECUTABLE="lut_processor"
fi

if [ -n "$EXECUTABLE" ]; then
    echo -e "${GREEN}✓ Build successful!${NC}"
    echo -e "${GREEN}✓ Executable created: build/$EXECUTABLE${NC}"
    echo ""
    echo -e "${GREEN}========================================${NC}"
    echo -e "${GREEN}         BUILD COMPLETED!${NC}"
    echo -e "${GREEN}========================================${NC}"
    echo ""
    echo "Usage:"
    echo "  cd build"
    echo "  ./$EXECUTABLE <input_image> <lut_cube_file> <output_image>"
    echo ""
    echo "Example:"
    echo "  ./$EXECUTABLE ../test.jpg ../lut.cube ../output.jpg"
else
    echo -e "${RED}✗ Executable not found after build${NC}"
    exit 1
fi
