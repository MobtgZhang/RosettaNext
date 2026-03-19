# RosettaNext 安装指南

## 项目简介

RosettaNext 是一个 AArch64 (Apple Silicon) 系统级模拟器，支持在 x86-64、AArch64、LoongArch64、RISC-V 64 等架构上运行 Apple Silicon 的二进制程序。

## 系统要求

### 支持的宿主机架构

| 架构 | 标识 |
|------|------|
| x86-64 / AMD64 | `x86_64` |
| AArch64 / ARM64 | `aarch64` |
| LoongArch64 | `loong64` |
| RISC-V 64 | `riscv64` |

### 依赖项

- **编译器**: GCC >= 7.0 或 Clang >= 6.0（需支持 C11 标准）
- **构建系统**: CMake >= 3.16
- **操作系统**: Linux（需要 POSIX 支持：mmap、mprotect、pthread）

### 安装依赖（各发行版）

**Ubuntu / Debian:**

```bash
sudo apt update
sudo apt install build-essential cmake
```

**Fedora / RHEL:**

```bash
sudo dnf install gcc cmake make
```

**Arch Linux:**

```bash
sudo pacman -S base-devel cmake
```

**openSUSE:**

```bash
sudo zypper install gcc cmake make
```

## 获取源代码

```bash
git clone https://github.com/your-repo/RosettaNext.git
cd RosettaNext
```

## 构建

项目提供 `build.sh` 脚本，支持 **Release** 和 **Debug** 两种构建模式。

### 构建 Debug 版本（默认）

```bash
./build.sh Debug
```

- 编译选项：`-g -O0`
- 启用 `ROSETTA_DEBUG` 宏
- **完整日志输出**（TRACE / DEBUG / INFO / WARN / ERROR / FATAL）
- 构建产物位于 `build/Debug/bin/rosetta_next`

### 构建 Release 版本

```bash
./build.sh Release
```

- 编译选项：`-O2`
- **日志已禁用**（仅保留 ERROR / FATAL 级别）
- 构建产物位于 `build/Release/bin/rosetta_next`

### 同时构建两个版本

```bash
./build.sh all
```

### 清理构建目录

```bash
./build.sh clean
```

## 目录结构

构建完成后的目录布局：

```
RosettaNext/
├── build/
│   ├── Debug/
│   │   └── bin/
│   │       └── rosetta_next    # Debug 版可执行文件
│   └── Release/
│       └── bin/
│           └── rosetta_next    # Release 版可执行文件
├── src/                        # 源代码
├── docs/                       # 文档
├── build.sh                    # 构建脚本
└── test.sh                     # 测试脚本
```

## 运行测试

使用 `test.sh` 脚本运行内置自测：

```bash
# 使用 Debug 版本运行测试（默认）
./test.sh

# 使用 Release 版本运行测试
./test.sh Release
```

如果对应版本尚未构建，测试脚本会自动触发构建。

## 使用方法

### 基本用法

```bash
# 运行内置自测
./build/Debug/bin/rosetta_next --test

# 加载并运行 AArch64 映像
./build/Release/bin/rosetta_next [选项] <映像文件>
```

### 命令行选项

| 选项 | 说明 |
|------|------|
| `-m, --memory <size>` | RAM 大小（单位：MB，默认 256） |
| `-e, --entry <addr>` | 入口地址（十六进制） |
| `-s, --step` | 单步执行模式 |
| `-n, --max-insns <n>` | 最大执行指令数 |
| `-i, --dump-ir` | 输出每个翻译块的 IR |
| `-v, --verbose` | 详细输出（Debug 级别日志） |
| `-q, --quiet` | 静默模式（仅显示错误） |
| `-t, --test` | 运行内置自测 |
| `-h, --help` | 显示帮助信息 |

### 示例

```bash
# 使用 512MB 内存运行映像
./build/Release/bin/rosetta_next -m 512 firmware.bin

# Debug 模式下单步执行，限制 1000 条指令
./build/Debug/bin/rosetta_next -s -n 1000 -v firmware.bin

# 指定入口点地址
./build/Release/bin/rosetta_next -e 0x800000000 -m 256 kernel.bin
```

## Debug vs Release 对比

| 特性 | Debug | Release |
|------|-------|---------|
| 优化级别 | `-O0` | `-O2` |
| 调试符号 | 有 (`-g`) | 无 |
| 日志输出 | 全部级别 | 仅 ERROR / FATAL |
| `ROSETTA_DEBUG` 宏 | 已定义 | 未定义 |
| 适用场景 | 开发、调试、测试 | 性能测试、生产运行 |

## 常见问题

### Q: 构建时提示 "Unsupported host architecture"

RosettaNext 目前仅支持 x86-64、AArch64、LoongArch64 和 RISC-V 64 架构。请检查你的 CPU 架构：

```bash
uname -m
```

### Q: 如何手动使用 CMake 构建？

```bash
mkdir -p build/Debug && cd build/Debug
cmake ../.. -DCMAKE_BUILD_TYPE=Debug
cmake --build . -j$(nproc)
```

### Q: Release 版本为什么没有日志？

Release 版本在编译期通过条件编译将 TRACE / DEBUG / INFO / WARN 级别的日志宏替换为空操作，确保零运行时开销。ERROR 和 FATAL 级别的日志始终保留，以确保关键错误信息不会丢失。
