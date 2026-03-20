# RosettaNext 功能特性

## 核心特性

### 动态二进制翻译 (DBT)

- **AArch64 指令解码**: 完整的 ARMv8-A 指令解码器，支持：
  - 数据处理指令 (ADD, SUB, AND, ORR, EOR, MOVZ, MOVK 等)
  - 分支指令 (B, BL, BR, BLR, RET, B.cond)
  - 加载/存储指令 (LDR, STR, LDP, STP)
  - 系统指令 (MSR, MRS, SVC, HVC, SMC, NOP)
  - SIMD/FP 指令支持框架

- **平台无关 IR (中间表示)**:
  - 三地址码格式，SSA 风格临时变量
  - IR 操作：算术、逻辑、移位、内存访问、分支、系统调用
  - 可输出 IR 用于调试 (`--dump-ir`)

- **多后端 JIT 代码生成**:
  - x86-64 后端 (主要开发平台)
  - AArch64 后端
  - LoongArch64 后端
  - RISC-V 64 后端

- **翻译缓存**:
  - 以 guest PC 为键的缓存查找
  - 避免重复翻译热点代码块
  - 支持缓存刷新

### 全系统模拟

- **CPU 状态完整建模**:
  - 31 个通用寄存器 (X0-X30)
  - SP, PC
  - 32 个 SIMD/FP 寄存器 (V0-V31, 128-bit)
  - PSTATE (NZCV, 中断掩码, 异常级别)
  - 系统寄存器 (SCTLR_EL1, TTBR0/1, TCR, MAIR, VBAR, ESR, FAR 等)

- **内存管理**:
  - Guest 物理内存：支持 RAM, ROM, MMIO 区域
  - AArch64 MMU：4 级页表翻译
  - TLB 缓存：加速虚拟地址翻译
  - 最多 64 个内存区域

- **设备模拟**:
  - Apple Interrupt Controller (AIC)
  - Apple Timer
  - UART 串口
  - NVMe 存储控制器
  - Device Tree 构建

### Apple Silicon 专有支持

- **Pointer Authentication Code (PAC)**:
  - 5 组密钥 (IA, IB, DA, DB, GA)
  - PACIA/PACIB/PACDA/PACDB 指令模拟
  - AUTIA/AUTIB/AUTDA/AUTDB 验证

- **Apple 系统寄存器**:
  - ACTLR_EL1 (辅助控制)
  - AMX 状态寄存器
  - CTRR (代码区域限制)
  - Apple 时钟基准
  - PMCR0 (性能监控)

- **设备树**:
  - 自动构建 Apple Silicon 风格设备树
  - 包含 CPU、中断控制器、内存、设备节点

### UEFI 支持

- **UEFI 固件环境**:
  - EFI System Table
  - Boot Services (GetMemoryMap, AllocatePool, FreePool, AllocatePages, FreePages)
  - Runtime Services (GetVariable, SetVariable, GetTime 桩)
  - UEFI Memory Map

- **三模块 EFI 架构**:
  - `aarch64emu-loader.efi` — UEFI Application 引导入口
  - `aarch64emu-cpu.efi` — DXE Driver, DBT 引擎
  - `aarch64emu-dev.efi` — DXE Driver, 设备 & MMU

- **SMC 陷入分发**:
  - Guest UEFI 调用 → SMC 指令 → 宿主机捕获 → 服务派发

## 支持的宿主机架构

| 架构 | 标识 | 后端代码生成 |
|------|------|-------------|
| x86-64 / AMD64 | `x86_64` | CodegenX86_64.c |
| AArch64 / ARM64 | `aarch64` | CodegenAArch64.c |
| LoongArch64 | `loong64` | CodegenLoong64.c |
| RISC-V 64 | `riscv64` | CodegenRiscV64.c |

## 双构建模式

| 构建模式 | 工具链 | 产物 | 用途 |
|----------|--------|------|------|
| 原生 (CMake) | GCC/Clang | `rosetta_next` 可执行文件 | 开发、调试、测试 |
| UEFI (EDK2) | EDK2 GCC5/CLANGPDB | 3 个 .efi 模块 | UEFI 固件集成 |

## 命令行选项 (原生构建)

| 选项 | 说明 |
|------|------|
| `-m, --memory <size>` | RAM 大小 (MB, 默认 256) |
| `-e, --entry <addr>` | 入口地址 (十六进制) |
| `-s, --step` | 单步执行模式 |
| `-n, --max-insns <n>` | 最大执行指令数 |
| `-i, --dump-ir` | 输出 IR |
| `-v, --verbose` | 详细日志 |
| `-q, --quiet` | 静默模式 |
| `-t, --test` | 运行内置自测 |
| `-h, --help` | 帮助信息 |

## 当前状态与路线图

### 已完成

- [x] 三模块架构 + Protocol 接口
- [x] AArch64 解码器
- [x] 平台无关 IR
- [x] 4 种宿主机后端框架
- [x] 执行引擎
- [x] 翻译缓存
- [x] Guest 内存 + MMU + TLB
- [x] 设备模拟 (AIC, Timer, UART, NVMe)
- [x] Apple PAC + 系统寄存器
- [x] UEFI 固件环境
- [x] EDK2 构建支持
- [x] 内置自测
- [x] QEMU 测试脚本

### 规划中

- [ ] 扩展 Boot Services (控制台协议, LoadImage, StartImage)
- [ ] 完整 UEFI Memory Map
- [ ] OpenCore 引导器对接
- [ ] macOS 内核加载支持
- [ ] GDB 远程调试 stub
- [ ] SIMD/FP 指令完整支持
- [ ] 性能优化 (链式翻译块, 内联缓存)
