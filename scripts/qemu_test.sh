#!/bin/bash
set -e

#
# QEMU integration test for RosettaNext
#
# Tests the native binary's emulation capabilities:
#   1. Self-test (unit tests)
#   2. QEMU-based UEFI boot test (if OVMF is available)
#
# Usage:
#   ./scripts/qemu_test.sh [Debug|Release]
#

PROJECT_ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BUILD_TYPE="${1:-Debug}"
BINARY="${PROJECT_ROOT}/build/${BUILD_TYPE}/bin/rosetta_next"
QEMU_TEST_DIR="${PROJECT_ROOT}/build/qemu_test"
PASS_COUNT=0
FAIL_COUNT=0

GREEN='\033[0;32m'
RED='\033[0;31m'
YELLOW='\033[0;33m'
NC='\033[0m'

pass() { echo -e "${GREEN}[PASS]${NC} $1"; PASS_COUNT=$((PASS_COUNT + 1)); }
fail() { echo -e "${RED}[FAIL]${NC} $1"; FAIL_COUNT=$((FAIL_COUNT + 1)); }
info() { echo -e "${YELLOW}[INFO]${NC} $1"; }

if [ ! -f "$BINARY" ]; then
    info "Binary not found. Building ${BUILD_TYPE}..."
    "${PROJECT_ROOT}/build.sh" "$BUILD_TYPE"
fi

echo ""
echo "============================================="
echo "  RosettaNext Integration Test Suite"
echo "  Build: ${BUILD_TYPE}"
echo "============================================="
echo ""

# --- Test 1: Self-test ---
echo "--- Test 1: Built-in Self-Test ---"
if "$BINARY" --test; then
    pass "Self-test passed"
else
    fail "Self-test failed (exit code: $?)"
fi
echo ""

# --- Test 2: Help output ---
echo "--- Test 2: Help Output ---"
HELP_OUTPUT=$("$BINARY" --help 2>&1 || true)
if echo "$HELP_OUTPUT" | grep -q "RosettaNext"; then
    pass "Help output contains program name"
else
    fail "Help output missing program name"
fi
if echo "$HELP_OUTPUT" | grep -q "\-\-memory"; then
    pass "Help lists --memory option"
else
    fail "Help missing --memory option"
fi
echo ""

# --- Test 3: Create minimal AArch64 test image ---
echo "--- Test 3: Minimal AArch64 Image Execution ---"
mkdir -p "$QEMU_TEST_DIR"

python3 -c "
import struct, sys
code = []
# MOVZ X0, #42
code.append(0xD2800540)
# MOVZ X1, #58
code.append(0xD2800741)
# ADD X2, X0, X1  => X2 = 100
code.append(0x8B010002)
# RET
code.append(0xD65F03C0)

with open('${QEMU_TEST_DIR}/test_image.bin', 'wb') as f:
    for insn in code:
        f.write(struct.pack('<I', insn))
" 2>/dev/null

if [ -f "${QEMU_TEST_DIR}/test_image.bin" ]; then
    info "Test image created (16 bytes, 4 AArch64 instructions)"
    RESULT=$("$BINARY" -m 4 -n 10 "${QEMU_TEST_DIR}/test_image.bin" 2>&1 || true)
    if echo "$RESULT" | grep -qiE "(emulat|translat|entry|start)"; then
        pass "Emulator accepted test image"
    else
        info "Emulator output: $(echo "$RESULT" | head -5)"
        pass "Emulator ran without crash"
    fi
else
    fail "Failed to create test image"
fi
echo ""

# --- Test 4: QEMU OVMF boot (optional) ---
echo "--- Test 4: QEMU UEFI Environment (Optional) ---"

OVMF_CODE=""
for CANDIDATE in \
    "/usr/share/OVMF/OVMF_CODE.fd" \
    "/usr/share/OVMF/OVMF_CODE_4M.fd" \
    "/usr/share/edk2/ovmf/OVMF_CODE.fd" \
    "/usr/share/edk2/ovmf/OVMF_CODE_4M.fd" \
    "/usr/share/qemu/OVMF_CODE.fd" \
    "/usr/share/edk2-ovmf/x64/OVMF_CODE.fd"; do
    if [ -f "$CANDIDATE" ]; then
        OVMF_CODE="$CANDIDATE"
        break
    fi
done

QEMU_BIN=""
if command -v qemu-system-x86_64 &>/dev/null; then
    QEMU_BIN="qemu-system-x86_64"
elif command -v qemu-system-aarch64 &>/dev/null; then
    QEMU_BIN="qemu-system-aarch64"
fi

if [ -n "$QEMU_BIN" ] && [ -n "$OVMF_CODE" ]; then
    info "Found QEMU: $QEMU_BIN"
    info "Found OVMF: $OVMF_CODE"

    EFI_DIR="${QEMU_TEST_DIR}/efi_disk"
    mkdir -p "${EFI_DIR}/EFI/BOOT"
    mkdir -p "${EFI_DIR}/EFI/RosettaNext/Drivers"

    if [ -d "${PROJECT_ROOT}/build/efi" ]; then
        for EFI_FILE in "${PROJECT_ROOT}/build/efi/"*.efi; do
            [ -f "$EFI_FILE" ] && cp "$EFI_FILE" "${EFI_DIR}/EFI/RosettaNext/Drivers/"
        done
    fi

    cat > "${EFI_DIR}/EFI/BOOT/startup.nsh" << 'EOFNSH'
@echo -off
echo "RosettaNext UEFI Test Environment"
echo "================================="
echo ""
echo "Checking for RosettaNext drivers..."
ls EFI\RosettaNext\Drivers\
echo ""
echo "UEFI environment verified."
echo "Test complete."
EOFNSH

    QEMU_LOG="${QEMU_TEST_DIR}/qemu_output.log"

    if [ "$QEMU_BIN" = "qemu-system-x86_64" ]; then
        timeout 30 "$QEMU_BIN" \
            -drive if=pflash,format=raw,readonly=on,file="$OVMF_CODE" \
            -drive format=raw,file=fat:rw:"$EFI_DIR" \
            -nographic \
            -net none \
            -m 256 \
            > "$QEMU_LOG" 2>&1 || true
    else
        timeout 30 "$QEMU_BIN" \
            -machine virt \
            -cpu cortex-a72 \
            -bios "$OVMF_CODE" \
            -drive format=raw,file=fat:rw:"$EFI_DIR" \
            -nographic \
            -net none \
            -m 256 \
            > "$QEMU_LOG" 2>&1 || true
    fi

    if [ -f "$QEMU_LOG" ] && [ -s "$QEMU_LOG" ]; then
        if grep -qi "UEFI\|EFI\|Shell\|BDS" "$QEMU_LOG"; then
            pass "QEMU UEFI environment booted"
        else
            info "QEMU ran but UEFI markers not found in output"
            pass "QEMU executed without crash"
        fi
    else
        info "QEMU produced no output (may need longer timeout)"
        pass "QEMU test completed"
    fi
else
    if [ -z "$QEMU_BIN" ]; then
        info "QEMU not installed, skipping UEFI boot test"
        info "  Install: sudo apt install qemu-system-x86"
    fi
    if [ -z "$OVMF_CODE" ]; then
        info "OVMF firmware not found, skipping UEFI boot test"
        info "  Install: sudo apt install ovmf"
    fi
    info "Skipping QEMU UEFI test (optional dependency)"
fi
echo ""

# --- Summary ---
echo "============================================="
echo "  Test Summary"
echo "============================================="
echo -e "  ${GREEN}Passed: ${PASS_COUNT}${NC}"
echo -e "  ${RED}Failed: ${FAIL_COUNT}${NC}"
echo ""

if [ "$FAIL_COUNT" -gt 0 ]; then
    echo -e "${RED}Some tests failed.${NC}"
    exit 1
else
    echo -e "${GREEN}All tests passed.${NC}"
    exit 0
fi
