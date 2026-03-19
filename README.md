# RosettaNext

**AArch64 (Apple Silicon) 系统级模拟器**（开发中），基于动态二进制翻译（DBT），目标是在 x86-64、AArch64、LoongArch64、RISC-V 64 等宿主机上运行 Apple Silicon 侧的二进制与启动流程。

## 项目简介

RosettaNext 是一个跨架构的 **动态二进制翻译器 + 全系统模拟器**，其思路类似 Apple Rosetta 2、QEMU、FEX-Emu 等：

- **前端**：将 AArch64 机器码解码为内部表示
- **中间层**：平台无关的 IR（中间表示）
- **后端**：根据宿主机架构（x86_64 / aarch64 / loong64 / riscv64）生成原生代码并执行
- **系统模拟**：内存、MMU、设备（UART、定时器等）、Apple 相关系统寄存器与 PAC 等

### 宿主机与 UEFI（设计一致）

四个支持的宿主机架构在真实机器上均可通过 **通用 UEFI 固件** 启动进入系统；本仓库的 **模拟器本身** 是普通 Linux 用户态程序，不依赖某一家的专有启动方式。  
设计上，Guest 侧也应提供符合 UEFI 规范的启动环境（系统表、内存图、Boot/Runtime Services 等），以便与 Apple Silicon / 标准 AArch64 UEFI 启动模型对齐——**这一部分目前尚未写完**（见下文「当前完成度」）。

### 当前完成度（诚实说明）

| 能力 | 状态 |
|------|------|
| AArch64 解码、IR、多后端代码生成、执行引擎、自测 | 已有基础实现 |
| 按指定入口加载裸映像并执行 | 支持 |
| **完整 Generic UEFI 启动链**（Boot Services、协议、加载引导器、ExitBootServices 后与内核交接等） | **未完成** |
| Guest 可见的 UEFI 系统表安装与完整服务模拟 | **仅雏形**：`src/uefi/` 中有内存映射、简化系统表写入与少量 Runtime 桩；主流程中 **尚未** 调用 `uefi_install_system_table`，无法视为可启动的 UEFI 固件 |

因此 README 描述的是 **目标与架构**；若你要跑通「像真机 UEFI 那样」的启动，仍需后续开发补齐 UEFI 层。

## 支持的宿主机架构

| 架构           | CMake 标识 |
|----------------|------------|
| x86-64 / AMD64 | `x86_64`   |
| AArch64 / ARM64| `aarch64`  |
| LoongArch64    | `loong64`  |
| RISC-V 64      | `riscv64`  |

## 系统要求

- **编译器**：GCC ≥ 7.0 或 Clang ≥ 6.0（C11）
- **构建系统**：CMake ≥ 3.16
- **操作系统**：Linux（需 POSIX：mmap、mprotect、pthread）

## 快速开始

### 构建

```bash
# Debug 版本（默认，带完整日志与调试符号）
./build.sh Debug

# Release 版本（优化、日志仅 ERROR/FATAL）
./build.sh Release

# 同时构建两种
./build.sh all

# 清理
./build.sh clean
```

可执行文件生成在：

- Debug：`build/Debug/bin/rosetta_next`
- Release：`build/Release/bin/rosetta_next`

### 运行自测

```bash
./test.sh           # 使用 Debug 版本
./test.sh Release   # 使用 Release 版本
```

### 基本用法

```bash
# 运行内置自测
./build/Debug/bin/rosetta_next --test

# 加载并运行 AArch64 映像
./build/Release/bin/rosetta_next [选项] <映像文件>
```

### 常用选项

| 选项 | 说明 |
|------|------|
| `-m, --memory <size>` | RAM 大小（MB，默认 256） |
| `-e, --entry <addr>`  | 入口地址（十六进制） |
| `-s, --step`         | 单步执行 |
| `-n, --max-insns <n>`| 最大执行指令数 |
| `-i, --dump-ir`      | 输出每个翻译块的 IR |
| `-v, --verbose`      | 详细日志 |
| `-t, --test`         | 运行自测 |
| `-h, --help`         | 帮助信息 |

示例：

```bash
./build/Release/bin/rosetta_next -m 512 firmware.bin
./build/Debug/bin/rosetta_next -s -n 1000 -v firmware.bin
```

## 项目结构

```
RosettaNext/
├── src/
│   ├── main.c              # 入口、命令行、自测
│   ├── core/               # 解码器、IR、翻译器、执行、TB 缓存
│   ├── backend/            # 各架构代码生成（x86_64, aarch64, loong64, riscv64）
│   ├── memory/             # 内存、MMU、TLB
│   ├── device/             # 设备抽象、UART、定时器、AIC、设备树
│   ├── apple/              # Apple 相关：系统寄存器、PAC
│   ├── uefi/               # UEFI 固件模拟（进行中：内存图/桩；完整启动未接好）
│   ├── utils/              # 日志、哈希等
│   └── include/rosetta/    # 公共头文件
├── docs/
│   └── INSTALL.md          # 安装与构建说明
├── ideas/
│   └── MacOS.md            # 架构与设计思路
├── build.sh                # 构建脚本
├── test.sh                 # 测试脚本
└── CMakeLists.txt
```

## 文档

- [安装与构建说明](docs/INSTALL.md) — 依赖、构建、常见问题
- [架构与设计思路](ideas/MacOS.md) — DBT 与系统模拟的整体设计

## 版本与路线图

当前版本：**0.1.0**（早期开发阶段）。

近期方向示例：接好 Guest UEFI（安装系统表、Boot Services、设备/控制台协议、与入口/映像加载策略一致），使「Generic UEFI 启动」在模拟器内真正闭环，而非仅宿主机侧使用 UEFI。

## 许可证

请参见仓库中的 LICENSE 文件（如有）。
