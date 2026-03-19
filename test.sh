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
    *)
        echo "Unknown build type: $BUILD_TYPE"
        echo "Usage: $0 [Release|Debug]"
        exit 1
        ;;
esac

BINARY="${PROJECT_ROOT}/build/${BUILD_TYPE}/bin/rosetta_next"

if [ ! -f "$BINARY" ]; then
    echo "Binary not found: $BINARY"
    echo "Building ${BUILD_TYPE} first..."
    "${PROJECT_ROOT}/build.sh" "$BUILD_TYPE"
fi

echo "=== RosettaNext Self-Test (${BUILD_TYPE}) ==="
echo ""

"$BINARY" --test
TEST_EXIT=$?

echo ""
if [ $TEST_EXIT -eq 0 ]; then
    echo "=== All tests passed (${BUILD_TYPE}) ==="
else
    echo "=== Tests FAILED (${BUILD_TYPE}, exit code: ${TEST_EXIT}) ==="
fi

exit $TEST_EXIT
