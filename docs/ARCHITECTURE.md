# RosettaNext 架构文档

## 概述

RosettaNext 是一个 AArch64 (Apple Silicon) 系统级模拟器，基于**动态二进制翻译 (DBT)** 技术，支持在 x86-64、AArch64、LoongArch64、RISC-V 64 等宿主机架构上运行 Apple Silicon 平台的二进制程序和启动流程。

项目采用**三模块 EFI 风格架构**（参考 [OpenCorePkg](https://github.com/acidanthera/OpenCorePkg)），通过 Protocol 接口实现模块间解耦。

## 三模块架构

```
┌─────────────────────────────────────────────────────────┐
│                     UEFI Firmware                       │
└────────────────────────┬────────────────────────────────┘
                         │ 加载
┌────────────────────────▼────────────────────────────────┐
│           aarch64emu-loader.efi （引导入口）              │
│  ┌─────────────────────────────────────────────────┐    │
│  │          EFI Module Loader（模块调度核心）         │    │
│  │   （解析配置 · 按需加载子模块 · 传递 Protocol）     │    │
│  └───────────────┬─────────────────┬───────────────┘    │
└──────────────────┼─────────────────┼────────────────────┘
                   │ 加载             │ 加载
   ┌───────────────▼──────────┐  ┌───▼─────────────────────┐
   │   aarch64emu-cpu.efi     │  │   aarch64emu-dev.efi     │
   │      （DBT 引擎模块）     │  │   （设备 & MMU 模拟模块） │
   │  ┌───────────────────┐   │  │  ┌───────┐  ┌────────┐  │
   │  │    前端解码器      │   │  │  │  AIC  │  │  NVMe  │  │
   │  │  (AArch64 解析)   │   │  │  │ (中断) │  │ (存储) │  │
   │  ├───────────────────┤   │  │  └───────┘  └────────┘  │
   │  │    IR 中间层       │◄──┼──┼─►┌───────┐  ┌────────┐  │
   │  │    (平台无关)      │   │  │  │  MMU  │  │ Timer  │  │
   │  ├───────────────────┤   │  │  │ (页表) │  │ (EL0)  │  │
   │  │   翻译缓存 (TC)    │   │  │  └───────┘  └────────┘  │
   │  ├───────────────────┤   │  │  ┌───────┐  ┌────────┐  │
   │  │   后端目标架构     │   │  │  │ UART  │  │ DevTree│  │
   │  │  ┌───────┐┌─────┐ │   │  │  │(串口) │  │(设备树)│  │
   │  │  │x86-64 ││loong│ │   │  │  └───────┘  └────────┘  │
   │  │  └───────┘└─────┘ │   │  └─────────────────────────┘
   │  │  ┌───────┐┌─────┐ │   │
   │  │  │ riscv ││arm64│ │   │
   │  │  └───────┘└─────┘ │   │
   │  └───────────────────┘   │
   └──────────────────────────┘
```

### 模块职责

| 模块 | EFI 产物 | 类型 | Protocol |
|------|----------|------|----------|
| **Loader** | `aarch64emu-loader.efi` | UEFI_APPLICATION | `AArch64EmuLoader` |
| **CpuEmu** | `aarch64emu-cpu.efi` | DXE_DRIVER | `EMU_CPU_PROTOCOL` |
| **DevEmu** | `aarch64emu-dev.efi` | DXE_DRIVER | `EMU_DEVICE_PROTOCOL` |

### 模块交互流程

1. UEFI 固件加载 `aarch64emu-cpu.efi` 和 `aarch64emu-dev.efi` 两个 DXE 驱动
2. 两个驱动各自安装对应的 Protocol 到 UEFI 协议数据库
3. `aarch64emu-loader.efi` 作为 UEFI 应用启动
4. Loader 通过 `LocateProtocol` 找到 CPU 和 Device Protocol
5. Loader 将两个 Protocol 连接，配置参数，启动模拟运行

## DBT 引擎 (CpuEmu)

### 执行流水线

```
AArch64 指令流
    │
    ▼
┌──────────┐
│ 前端解码  │  Decoder: 将 32 位 AArch64 指令解码为结构化表示
│ (Decoder) │  支持：算术/逻辑/移位/分支/系统/SIMD 等
└────┬─────┘
     ▼
┌──────────┐
│ IR 翻译   │  Translator: AArch64 → 平台无关 IR（三地址码，SSA 风格）
│(Translator)│  IR 操作：MOVI/ADD/SUB/AND/OR/SHL/SHR/LOAD/STORE/BR 等
└────┬─────┘
     ▼
┌──────────┐
│ 翻译缓存  │  Tcache: 以 guest PC 为键缓存已翻译的 IR 块
│ (Tcache)  │  命中则跳过 decode + translate
└────┬─────┘
     ▼
┌──────────┐
│ 后端代码  │  Backend: IR → 宿主机原生代码
│ 生成      │  支持 4 种宿主机：x86-64、AArch64、LoongArch64、RISC-V 64
│(Codegen) │
└────┬─────┘
     ▼
┌──────────┐
│ 执行引擎  │  ExecEngine: 运行生成的原生代码
│(ExecEngine)│ 处理 SMC/HVC 陷入、异常、单步调试
└──────────┘
```

### 后端架构支持

| 后端 | 文件 | 状态 |
|------|------|------|
| x86-64 | `Backend/X86_64/CodegenX86_64.c` | 主要开发平台 |
| AArch64 | `Backend/AArch64/CodegenAArch64.c` | 已实现 |
| LoongArch64 | `Backend/LoongArch64/CodegenLoong64.c` | 已实现 |
| RISC-V 64 | `Backend/RiscV64/CodegenRiscV64.c` | 已实现 |

## 设备 & MMU 模拟 (DevEmu)

### 内存子系统

- **guest_memory_t**: 管理 guest 物理地址空间 (RAM/ROM/MMIO 区域)
- **mmu_t**: AArch64 4 级页表翻译 (VA → PA)
- **tlb_t**: TLB 缓存，加速地址翻译

### 设备模拟

| 设备 | 描述 | MMIO 基址 |
|------|------|-----------|
| **AIC** | Apple Interrupt Controller | 0x23B100000 |
| **Timer** | Apple 定时器 | 0x23B000000 |
| **UART** | 串口 I/O | 0x235200000 |
| **NVMe** | NVMe 存储控制器 | 0x23C000000 |

### Apple 专有支持

- **PAC (Pointer Authentication)**: 指针认证码模拟
- **系统寄存器**: Apple 专有的 MSR/MRS 系统寄存器 (ACTLR_EL1, AMX, CTRR, PMCR0 等)
- **设备树**: Apple 设备树构建

## UEFI 支持

### 固件区布局

```
UEFI_FIRMWARE_BASE (0x80000000)
├── 0x000: EFI System Table
├── 0x200: EFI Boot Services Table
├── 0x400: EFI Runtime Services Table
└── 0x800: AArch64 SMC Trampoline Code
```

### 实现的 UEFI 服务

**Boot Services:**
- GetMemoryMap
- AllocatePool / FreePool
- AllocatePages / FreePages

**Runtime Services:**
- GetVariable / SetVariable (桩)
- GetTime (桩)

### SMC 陷入机制

Guest 侧的 UEFI 服务调用通过 AArch64 SMC 指令陷入宿主机：

```
; Guest 侧桩代码
MOV X0, #service_id
SMC #0
RET
```

宿主机执行引擎捕获 SMC 异常，根据 `service_id` 派发到对应的 Boot/Runtime Service 处理函数。

## 双构建模式

### 原生构建 (CMake)

用于开发、调试和单元测试。生成一个包含所有模块的单独可执行文件 `rosetta_next`。

```
CMakeLists.txt → rosetta_next (单体二进制)
```

### UEFI 构建 (EDK2)

生成标准 UEFI PE32+ EFI 模块，可在真实 UEFI 固件或 OVMF 中加载。

```
RosettaNextPkg.dsc → aarch64emu-loader.efi
                    → aarch64emu-cpu.efi
                    → aarch64emu-dev.efi
```

两种构建模式通过 `ROSETTA_UEFI_BUILD` 宏区分，共享核心源码。

## 目录结构

```
RosettaNext/
├── Include/Aarch64Emu/         公共头文件
│   ├── Protocol/               模块间 Protocol 接口定义
│   ├── UefiCompat.h            UEFI/POSIX 兼容层
│   └── *.h                     类型、接口、工具
├── Library/AArch64EmuLib/      共享工具库 (日志、哈希表)
├── Loader/AArch64EmuLoader/    引导入口模块
├── CpuEmu/AArch64EmuCpu/       DBT 引擎模块
│   └── Backend/                多架构代码生成后端
├── DevEmu/AArch64EmuDev/       设备 & MMU 模拟模块
│   ├── Memory/                 内存、MMU、TLB
│   ├── Device/                 设备模拟
│   ├── Apple/                  Apple 专有功能
│   └── Uefi/                   UEFI 固件模拟
├── docs/                       文档
├── scripts/                    构建与测试脚本
├── RosettaNextPkg.dsc          EDK2 平台描述
├── RosettaNextPkg.dec          EDK2 包声明
├── RosettaNextPkg.fdf          EDK2 固件布局
└── CMakeLists.txt              CMake 原生构建
```
