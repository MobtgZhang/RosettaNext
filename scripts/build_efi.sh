#!/bin/bash
set -e

#
# Build RosettaNext UEFI EFI modules using EDK2 (edk2/tianocore)
#
# Prerequisites:
#   - EDK2 source tree (WORKSPACE set, or auto-detected)
#   - nasm, iasl, GCC or Clang
#
# Produces:
#   - aarch64emu-loader.efi (AArch64EmuLoader)
#   - aarch64emu-cpu.efi    (AArch64EmuCpu)
#   - aarch64emu-dev.efi    (AArch64EmuDev)
#

PROJECT_ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BUILD_TARGET="${2:-RELEASE}"
TOOLCHAIN="${TOOLCHAIN:-GCC5}"

HOST_ARCH=$(uname -m)
case "$HOST_ARCH" in
    x86_64|amd64)    EDK2_ARCH="X64" ;;
    aarch64|arm64)   EDK2_ARCH="AARCH64" ;;
    riscv64)         EDK2_ARCH="RISCV64" ;;
    loongarch64)     EDK2_ARCH="LOONGARCH64" ;;
    *)
        echo "ERROR: Unsupported host architecture: $HOST_ARCH"
        exit 1
        ;;
esac

if [ -z "$WORKSPACE" ]; then
    if [ -d "$PROJECT_ROOT/../edk2" ]; then
        export WORKSPACE="$PROJECT_ROOT/.."
        export PACKAGES_PATH="$PROJECT_ROOT/../edk2:$PROJECT_ROOT"
    elif [ -d "/opt/edk2" ]; then
        export WORKSPACE="/opt/edk2"
        export PACKAGES_PATH="/opt/edk2:$PROJECT_ROOT"
    else
        echo "ERROR: EDK2 workspace not found."
        echo ""
        echo "Set WORKSPACE environment variable to your EDK2 tree, or"
        echo "place the edk2 source alongside this project:"
        echo ""
        echo "  git clone https://github.com/tianocore/edk2.git ../edk2"
        echo "  cd ../edk2 && git submodule update --init && cd -"
        echo "  source ../edk2/edksetup.sh"
        echo ""
        echo "Then re-run: $0"
        exit 1
    fi
fi

if [ -z "$PACKAGES_PATH" ]; then
    export PACKAGES_PATH="${WORKSPACE}:${PROJECT_ROOT}"
fi

echo "=== RosettaNext UEFI Build ==="
echo "  WORKSPACE:     $WORKSPACE"
echo "  PACKAGES_PATH: $PACKAGES_PATH"
echo "  Architecture:  $EDK2_ARCH"
echo "  Build target:  $BUILD_TARGET"
echo "  Toolchain:     $TOOLCHAIN"
echo ""

if [ -f "${WORKSPACE}/edksetup.sh" ]; then
    cd "$WORKSPACE"
    source edksetup.sh --reconfig 2>/dev/null || source edksetup.sh
    cd "$PROJECT_ROOT"
fi

build \
    -a "$EDK2_ARCH" \
    -t "$TOOLCHAIN" \
    -b "$BUILD_TARGET" \
    -p "RosettaNextPkg/RosettaNextPkg.dsc" \
    -D ROSETTA_UEFI_BUILD=1

BUILD_OUTPUT="${WORKSPACE}/Build/RosettaNextPkg/${BUILD_TARGET}_${TOOLCHAIN}/${EDK2_ARCH}"

echo ""
echo "=== Build Complete ==="
echo ""

OUTPUT_DIR="${PROJECT_ROOT}/build/efi"
mkdir -p "$OUTPUT_DIR"

for MODULE in AArch64EmuLoader AArch64EmuCpu AArch64EmuDev; do
    EFI_FILE="${BUILD_OUTPUT}/${MODULE}.efi"
    if [ -f "$EFI_FILE" ]; then
        cp "$EFI_FILE" "$OUTPUT_DIR/"
        echo "  [OK] $MODULE.efi -> build/efi/"
    else
        echo "  [!!] $MODULE.efi not found at $EFI_FILE"
    fi
done

echo ""
echo "EFI modules are in: ${OUTPUT_DIR}/"
echo ""
echo "Rename for deployment:"
echo "  cp ${OUTPUT_DIR}/AArch64EmuLoader.efi aarch64emu-loader.efi"
echo "  cp ${OUTPUT_DIR}/AArch64EmuCpu.efi    aarch64emu-cpu.efi"
echo "  cp ${OUTPUT_DIR}/AArch64EmuDev.efi    aarch64emu-dev.efi"
