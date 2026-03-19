#!/bin/bash
set -e

PROJECT_ROOT="$(cd "$(dirname "$0")" && pwd)"
BUILD_TYPE="${1:-Debug}"

case "$BUILD_TYPE" in
    release|Release|RELEASE)
        BUILD_TYPE="Release"
        ;;
    debug|Debug|DEBUG)
        BUILD_TYPE="Debug"
        ;;
    all|ALL)
        echo "=== Building both Release and Debug ==="
        "$0" Release
        "$0" Debug
        exit 0
        ;;
    clean)
        echo "Cleaning build directories..."
        rm -rf "${PROJECT_ROOT}/build/Release" "${PROJECT_ROOT}/build/Debug"
        echo "Done."
        exit 0
        ;;
    *)
        echo "Unknown build type: $BUILD_TYPE"
        echo "Usage: $0 [Release|Debug|all|clean]"
        echo ""
        echo "  Release  - Optimized build, logs disabled (except ERROR/FATAL)"
        echo "  Debug    - Debug build with full logging and symbols"
        echo "  all      - Build both Release and Debug"
        echo "  clean    - Remove all build artifacts"
        exit 1
        ;;
esac

BUILD_DIR="${PROJECT_ROOT}/build/${BUILD_TYPE}"
mkdir -p "$BUILD_DIR"

echo "=== Building RosettaNext (${BUILD_TYPE}) ==="
echo "Build directory: ${BUILD_DIR}"
echo ""

cd "$BUILD_DIR"
cmake "${PROJECT_ROOT}" -DCMAKE_BUILD_TYPE="${BUILD_TYPE}"

NPROC=$(nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 4)
cmake --build . -j "${NPROC}"

echo ""
echo "=== Build complete (${BUILD_TYPE}) ==="
echo "Binary: ${BUILD_DIR}/bin/rosetta_next"
