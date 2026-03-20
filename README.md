# RosettaNext

**AArch64 (Apple Silicon) 系统级模拟器**，基于动态二进制翻译（DBT），支持在 x86-64、AArch64、LoongArch64、RISC-V 64 等宿主机上运行 Apple Silicon 平台的二进制程序与 UEFI 启动流程。

## 特性

- **动态二进制翻译**: AArch64 前端解码 → 平台无关 IR → 多后端 JIT 代码生成
- **四种宿主机架构**: x86-64, AArch64, LoongArch64, RISC-V 64
- **三模块 EFI 架构**: Loader + CpuEmu + DevEmu，Protocol 接口解耦
- **全系统模拟**: CPU 状态、内存/MMU/TLB、设备（AIC/Timer/UART/NVMe）
- **Apple Silicon 支持**: PAC 指针认证、Apple 系统寄存器、设备树
- **UEFI 兼容**: 系统表、Boot/Runtime Services、SMC 陷入机制
- **双构建模式**: CMake 原生构建 + EDK2 UEFI 构建

## 架构

```
┌─────────────────────────────────────────────────────────┐
│                     UEFI Firmware                       │
└────────────────────────┬────────────────────────────────┘
                         │
┌────────────────────────▼────────────────────────────────┐
│             aarch64emu-loader.efi (引导入口)              │
│         配置解析 · 模块加载 · Protocol 连接               │
└───────────────┬─────────────────┬───────────────────────┘
                │                 │
   ┌────────────▼─────────┐  ┌───▼──────────────────────┐
   │  aarch64emu-cpu.efi  │  │  aarch64emu-dev.efi      │
   │     (DBT 引擎)       │  │  (设备 & MMU 模拟)        │
   │  解码→IR→JIT→执行     │  │  内存·MMU·AIC·NVMe·UEFI  │
   └──────────────────────┘  └──────────────────────────┘
```

## 快速开始

### 依赖

```bash
# Ubuntu / Debian
sudo apt install build-essential cmake

# 可选：QEMU 测试
sudo apt install qemu-system-x86 ovmf
```

### 构建

```bash
# Debug 版本（带调试信息和完整日志）
./build.sh Debug

# Release 版本（优化）
./build.sh Release

# 清理
./build.sh clean
```

### 运行自测

```bash
./test.sh                # Debug 版本
./test.sh Release        # Release 版本
```

### QEMU 集成测试

```bash
./scripts/qemu_test.sh
```

### UEFI 构建 (.efi 模块)

```bash
# 需要先配置 EDK2 环境
./scripts/build_efi.sh
```

产物：`aarch64emu-loader.efi`, `aarch64emu-cpu.efi`, `aarch64emu-dev.efi`

### 基本用法

```bash
# 运行 AArch64 映像
./build/Release/bin/rosetta_next -m 256 firmware.bin

# 单步执行，输出 IR
./build/Debug/bin/rosetta_next -s -i -v firmware.bin
```

| 选项 | 说明 |
|------|------|
| `-m, --memory <MB>` | RAM 大小（默认 256） |
| `-e, --entry <hex>` | 入口地址 |
| `-s, --step` | 单步执行 |
| `-n, --max-insns <n>` | 最大指令数 |
| `-i, --dump-ir` | 输出 IR |
| `-v, --verbose` | 详细日志 |
| `-t, --test` | 运行自测 |

## 项目结构

```
RosettaNext/
├── Include/Aarch64Emu/             公共头文件
│   ├── Protocol/                   模块间 Protocol 接口
│   │   ├── AArch64EmuLoader.h      Loader 协议
│   │   ├── AArch64EmuCpu.h         CPU 模拟协议
│   │   └── AArch64EmuDevice.h      设备模拟协议
│   ├── UefiCompat.h                UEFI/POSIX 兼容层
│   └── *.h                         类型、接口定义
├── Library/AArch64EmuLib/          共享工具库（日志、哈希表）
│   └── AArch64EmuLib.inf           EDK2 库描述
├── Loader/AArch64EmuLoader/        引导入口模块
│   ├── *.c                         配置、模块加载、运行逻辑
│   ├── UefiEntry.c                 UEFI 入口点
│   └── AArch64EmuLoader.inf        EDK2 模块描述
├── CpuEmu/AArch64EmuCpu/           DBT 引擎模块
│   ├── *.c                         解码、IR、翻译、缓存、执行
│   ├── Backend/                    多架构代码生成后端
│   │   ├── X86_64/
│   │   ├── AArch64/
│   │   ├── LoongArch64/
│   │   └── RiscV64/
│   ├── UefiEntry.c                 UEFI DXE 入口点
│   └── AArch64EmuCpu.inf           EDK2 模块描述
├── DevEmu/AArch64EmuDev/           设备 & MMU 模拟模块
│   ├── Memory/                     内存、MMU、TLB
│   ├── Device/                     设备（AIC、Timer、UART、NVMe）
│   ├── Apple/                      PAC、Apple 系统寄存器
│   ├── Uefi/                       UEFI 固件模拟
│   ├── UefiEntry.c                 UEFI DXE 入口点
│   └── AArch64EmuDev.inf           EDK2 模块描述
├── docs/
│   ├── ARCHITECTURE.md             架构文档
│   ├── FEATURES.md                 功能特性
│   └── INSTALL.md                  安装与构建指南
├── scripts/
│   ├── build_efi.sh                UEFI EFI 构建脚本
│   └── qemu_test.sh                QEMU 集成测试
├── ideas/
│   └── MacOS.md                    设计思路
├── RosettaNextPkg.dsc              EDK2 平台描述
├── RosettaNextPkg.dec              EDK2 包声明
├── RosettaNextPkg.fdf              EDK2 固件布局
├── CMakeLists.txt                  CMake 原生构建
├── build.sh                        构建脚本
├── test.sh                         测试脚本
└── LICENSE                         BSD-3-Clause
```

## 文档

- [架构文档](docs/ARCHITECTURE.md) — 三模块架构、DBT 流水线、UEFI 支持
- [功能特性](docs/FEATURES.md) — 完整功能列表与路线图
- [安装指南](docs/INSTALL.md) — 依赖、构建、测试、常见问题
- [设计思路](ideas/MacOS.md) — DBT 与系统模拟的整体设计

## 版本

当前版本：**0.3.0**

- v0.3.0 — EDK2 集成、UEFI 入口点、QEMU 测试、项目重构
- v0.2.0 — 三模块架构重构
- v0.1.0 — 初始原型

## 致谢

- [OpenCorePkg](https://github.com/acidanthera/OpenCorePkg) — 三模块 EFI 架构参考
- [QEMU](https://www.qemu.org/) — DBT 技术参考
- [FEX-Emu](https://fex-emu.com/) — 动态翻译参考

## 许可证

[BSD-3-Clause](LICENSE)
