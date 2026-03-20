# RosettaNext 安装与构建指南

## 系统要求

### 支持的宿主机架构

| 架构 | 标识 |
|------|------|
| x86-64 / AMD64 | `x86_64` |
| AArch64 / ARM64 | `aarch64` |
| LoongArch64 | `loong64` |
| RISC-V 64 | `riscv64` |

### 基本依赖

| 依赖 | 最低版本 | 说明 |
|------|---------|------|
| GCC 或 Clang | GCC ≥ 7.0 / Clang ≥ 6.0 | C11 编译器 |
| CMake | ≥ 3.16 | 原生构建系统 |
| Linux | 内核 ≥ 4.x | POSIX (mmap, mprotect, pthread) |
| Python 3 | ≥ 3.6 | 测试脚本 (可选) |

### UEFI 构建额外依赖 (可选)

| 依赖 | 说明 |
|------|------|
| EDK2 | UEFI 固件开发环境 |
| nasm | 汇编器 |
| iasl | ACPI 编译器 |

### QEMU 测试额外依赖 (可选)

| 依赖 | 说明 |
|------|------|
| QEMU | 系统模拟器 (qemu-system-x86_64) |
| OVMF | UEFI 固件 (ovmf 包) |

## 安装依赖

### Ubuntu / Debian

```bash
# 基本依赖
sudo apt update
sudo apt install build-essential cmake

# QEMU 测试依赖 (可选)
sudo apt install qemu-system-x86 ovmf

# EDK2 UEFI 构建依赖 (可选)
sudo apt install nasm iasl uuid-dev python3
```

### Fedora / RHEL

```bash
sudo dnf install gcc cmake make

# 可选
sudo dnf install qemu-system-x86 edk2-ovmf nasm iasl
```

### Arch Linux

```bash
sudo pacman -S base-devel cmake

# 可选
sudo pacman -S qemu-full edk2-ovmf nasm iasl
```

### openSUSE

```bash
sudo zypper install gcc cmake make

# 可选
sudo zypper install qemu-x86 qemu-ovmf-x86_64 nasm iasl
```

## 获取源代码

```bash
git clone https://github.com/your-repo/RosettaNext.git
cd RosettaNext
```

## 构建方式一：原生构建 (CMake)

用于开发、调试和测试，生成单体可执行文件。

### Debug 版本 (默认)

```bash
./build.sh Debug
```

- 编译选项：`-g -O0 -DROSETTA_DEBUG=1`
- 完整日志输出
- 产物：`build/Debug/bin/rosetta_next`

### Release 版本

```bash
./build.sh Release
```

- 编译选项：`-O2`
- 仅 ERROR/FATAL 日志
- 产物：`build/Release/bin/rosetta_next`

### 其他选项

```bash
./build.sh all     # 同时构建 Debug 和 Release
./build.sh clean   # 清理所有构建目录
```

### 手动 CMake 构建

```bash
mkdir -p build/Debug && cd build/Debug
cmake ../.. -DCMAKE_BUILD_TYPE=Debug
cmake --build . -j$(nproc)
```

## 构建方式二：UEFI 构建 (EDK2)

生成标准 UEFI PE32+ 模块。

### 准备 EDK2 环境

```bash
# 克隆 EDK2
git clone https://github.com/tianocore/edk2.git ../edk2
cd ../edk2
git submodule update --init
make -C BaseTools
source edksetup.sh
cd -
```

### 构建 EFI 模块

```bash
./scripts/build_efi.sh
```

或指定构建目标：

```bash
TOOLCHAIN=GCC5 ./scripts/build_efi.sh _ RELEASE
```

### 构建产物

| 模块 | 文件 | 类型 |
|------|------|------|
| Loader | `aarch64emu-loader.efi` | UEFI Application |
| CpuEmu | `aarch64emu-cpu.efi` | DXE Driver |
| DevEmu | `aarch64emu-dev.efi` | DXE Driver |

产物位于 `build/efi/` 目录。

## 运行测试

### 内置自测

```bash
./test.sh           # Debug 版本
./test.sh Release   # Release 版本
```

### QEMU 集成测试

```bash
./scripts/qemu_test.sh           # Debug 版本
./scripts/qemu_test.sh Release   # Release 版本
```

测试内容：
1. 内置自测 (CPU 状态、解码、IR、翻译、内存、设备树、Protocol)
2. 帮助输出验证
3. 最小 AArch64 映像执行
4. QEMU UEFI 环境启动 (需要 QEMU + OVMF)

## 使用方法

### 运行自测

```bash
./build/Debug/bin/rosetta_next --test
```

### 加载 AArch64 映像

```bash
./build/Release/bin/rosetta_next [选项] <映像文件>
```

### 示例

```bash
# 256MB 内存运行固件映像
./build/Release/bin/rosetta_next -m 256 firmware.bin

# 单步执行，限制 1000 条指令，输出 IR
./build/Debug/bin/rosetta_next -s -n 1000 -i -v firmware.bin

# 指定入口地址
./build/Release/bin/rosetta_next -e 0x800000000 -m 512 kernel.bin
```

## Debug vs Release 对比

| 特性 | Debug | Release |
|------|-------|---------|
| 优化级别 | `-O0` | `-O2` |
| 调试符号 | 有 (`-g`) | 无 |
| 日志输出 | 全部级别 | 仅 ERROR/FATAL |
| `ROSETTA_DEBUG` 宏 | 已定义 | 未定义 |
| 适用场景 | 开发、调试 | 性能测试、部署 |

## 常见问题

### Q: 构建时提示 "Unsupported host architecture"

当前支持 x86-64、AArch64、LoongArch64、RISC-V 64。检查架构：

```bash
uname -m
```

### Q: EDK2 构建找不到 WORKSPACE

确保已正确设置 EDK2 环境：

```bash
source /path/to/edk2/edksetup.sh
export PACKAGES_PATH="/path/to/edk2:/path/to/RosettaNext"
```

### Q: QEMU 测试提示找不到 OVMF

安装 OVMF 固件：

```bash
# Ubuntu/Debian
sudo apt install ovmf

# Fedora
sudo dnf install edk2-ovmf
```

### Q: Release 版本为什么没有日志？

Release 编译时，TRACE/DEBUG/INFO/WARN 级别的日志宏被替换为空操作，确保零运行时开销。ERROR/FATAL 始终保留。
