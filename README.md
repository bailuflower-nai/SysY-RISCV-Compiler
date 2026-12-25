# SysY-RISCV-Compiler

一个从零使用纯 C（C11，约 1.4 万行代码）实现的面向 **RISC-V 64** 架构的 **SysY（C 语言子集）编译器**（全国大学生计算机系统能力大赛编译系统设计赛参赛项目）。

项目无第三方编译器框架依赖，完整实现了从词法/语法/语义分析、三地址码（TAC）与控制流图（CFG）构建、**静态单赋值（SSA）中端优化管线**，到线性扫描寄存器分配、RISC-V 64 目标汇编生成及汇编级窥孔优化的全流程。

---

## 核心特性

### 1. 前端（Frontend）
- **词法分析（`LEXER/`）**：手写确定性有穷自动机（DFA），支持整型/浮点字面量、行注释与块注释、关键字与运算符识别。
- **语法分析（`PARSER/`）**：手写递归下降分析器构建抽象语法树（AST），对长加法链等右递归表达式进行展平处理，防止深层递归栈溢出。
- **语义分析（`IR/SEMANTIC/`）**：基于哈希符号表与作用域工作栈完成类型检查、作用域解析与 `const` 常量编译期求值内联。
- **中间代码与控制流图（`IR/TAC-CFG/`）**：生成带类型标记的三地址码（TAC）并划分基本块、构建控制流图（CFG）。

### 2. SSA 框架与中端优化管线（Middle-end）
在开启 `-O1` 后，编译器在 TAC/CFG 上依次执行局部优化、SSA 构建与迭代式全局优化、SSA 反构及后 SSA 优化：

- **SSA 构建（`IR/Global_optimization/IN_SSA/`）**：
  - 使用 **Lengauer-Tarjan 算法** 计算支配树（`dom_semi_analysis.c`）。
  - 结合活跃变量分析计算支配边界并插入 **Semi-pruned $\phi$ 函数**（`phiset_analysis.c`）。
  - 沿支配树先序遍历完成变量版本重命名与局部变量寄存器提升（`SSA.c`）。
  - 过程间函数纯度与副作用分析（`XX_Calling.c`），为 GVN/LICM/DCE 提供调用安全性信息。
- **核心 SSA 全局优化遍（`IR/Global_optimization/`）**：
  - **稀疏条件常量传播（SCCP，`SCCP.c`）**：基于单调 Lattice 理论与基本块可达性过滤，避免循环回边 $\phi$ 函数引发的 Lattice 震荡，同步折叠常量与剪除不可达分支。
  - **活跃变量分析与死代码消除（`active_analysis.c`、`DCE.c`）**：同时具备基于数据流的活跃性分析与基于 SSA Use 计数的迭代 DCE，支持消除无副作用纯函数的冗余调用。
  - **循环不变量外提（LICM，`LICM.c`）**：基于支配关系与回边识别嵌套循环，由内向外将无副作用表达式与安全 `load` 外提至循环前置块。
  - **全局值编号（GVN，`GVN.c`）**：结合支配树与表达式哈希消除公共子表达式；引入存储失效标记（`ifstored`）与函数纯度分析，在保证内存一致性的前提下安全消除冗余 `load` 与纯函数调用。
- **SSA 反构与后 SSA 优化**：
  - **Out-of-SSA（`OUT_SSA.c`）**：支持关键边（Critical Edge）分割插入中间块，以及并行复制环（Copy Cycle）打破。
  - **嵌套循环访存变换（`LOOP_tran.c`）**：模式识别三层嵌套矩阵乘类循环并引入临时行缓存提升局部性。
  - **单基本块函数内联（`Function_elim.c`）** 与 **冗余 `mov` 清理（`mov_cleaning.c`）**。

### 3. 后端（Backend）
- **线性扫描寄存器分配（`BACKEND/Reg_allocation.c`）**：基于活跃区间分别管理 RISC-V 整型寄存器（`t0-t6`、`s0-s11`、`a0-a7`）与浮点寄存器（`ft`、`fs`、`fa`）；优先为跨函数调用变量分配 callee-saved 寄存器，寄存器不足时自动分配栈帧溢出槽（Spill Slot）。
- **RISC-V 64 代码生成（`BACKEND/ASM.c`）**：生成标准 RISC-V 64 汇编，完整支持函数调用约定、栈帧管理、整数与单精度浮点运算及数组访存。
- **汇编级窥孔优化（`BACKEND/peephole.c`）**：基于汇编块划分与全局寄存器活跃性分析，消除冗余加载（删除或转为 `mv`）及紧邻标签的冗余无条件跳转。

---

## 编译管线架构

```mermaid
flowchart LR
    A[SysY 源码 .sy] --> B[词法分析 Lexer]
    B --> C[语法分析 Parser / AST]
    C --> D[语义分析 & 符号表]
    D --> E[TAC & CFG 生成]
    E --> F[局部优化<br/>常量折叠 / 不可达清理 / 活跃分析]
    F --> G[SSA 构建<br/>Lengauer-Tarjan 支配树 & Semi-pruned Phi]
    G --> H[SSA 全局优化迭代<br/>SCCP → DCE → LICM → GVN → DCE]
    H --> I[Out-of-SSA<br/>关键边分割 & 复制环消解]
    I --> J[后 SSA 优化<br/>循环变换 / 函数内联 / mov 清理]
    J --> K[线性扫描寄存器分配]
    K --> L[RISC-V 64 汇编生成]
    L --> M[汇编级窥孔优化 Peephole]
    M --> N[目标汇编 .s]
```

---

## 目录结构

```text
.
├── Compiler_main.c                 # 编译器入口与命令行解析
├── Basic_datastructure.h           # AST、符号表、TAC、CFG、SSA 核心数据结构定义
├── Makefile                        # 构建脚本（支持 clang / gcc）
├── LEXER/                          # 词法分析器（手写 DFA）
├── PARSER/                         # 递归下降语法分析器
├── IR/
│   ├── SEMANTIC/                   # 语义分析与符号表管理
│   ├── TAC-CFG/                    # 三地址码与控制流图构建、优化管线调度
│   ├── Local_optimization/         # 常量折叠、可达性、活跃变量分析、寄存器重编号等
│   ├── Global_optimization/
│   │   ├── IN_SSA/                 # Lengauer-Tarjan 支配树、Phi 插入、SSA 重命名、纯度分析
│   │   ├── SCCP.c                  # 稀疏条件常量传播
│   │   ├── LICM.c                  # 循环不变量外提
│   │   ├── GVN.c                   # 全局值编号
│   │   ├── DCE.c                   # 死代码消除
│   │   ├── OUT_SSA.c               # SSA 反构
│   │   └── LOOP_tran.c             # 嵌套循环访存变换
│   ├── Function_elim.c             # 单基本块函数内联
│   └── mov_cleaning.c              # 冗余 mov 清理
├── BACKEND/
│   ├── Reg_allocation.c            # 线性扫描寄存器分配
│   ├── ASM.c                       # RISC-V 64 汇编生成
│   └── peephole.c / peephole.h     # 汇编级窥孔优化
├── runtime/                        # SysY 运行时库（sylib.c / sylib.h）
├── examples/                       # 示例 SysY 测试程序
└── docs/
    └── design.md                   # 详细编译器架构与优化设计文档
```

---

## 快速开始

### 1. 编译编译器

环境依赖：`clang`（或 `gcc`）及 `make`。

```bash
make
# 如需使用 gcc 编译：
# make CC=gcc
```

编译完成后会在项目根目录生成可执行文件 `./compiler`。

### 2. 编译 SysY 源码为 RISC-V 64 汇编

```bash
# 开启 -O1 中端与后端优化
./compiler -S examples/demo.sy -o demo.s -O1

# 不开启优化（-O0）
./compiler -S examples/demo.sy -o demo_O0.s

# 可选：打印优化后的 TAC IR 与 CFG 结构
./compiler -S examples/demo.sy -o demo.s -O1 --dump-ir
```

命令行选项说明：
- `-S`：输出 RISC-V 64 汇编代码
- `-o <file>`：指定输出汇编文件路径
- `-O1`：启用完整 SSA 中端优化管线及后端窥孔优化
- `--dump-ir`：向标准输出打印最终 TAC 与各函数 CFG
- `-h, --help`：查看帮助信息

### 3. 交叉链接并在 QEMU 上运行验证

如本机已安装 RISC-V 交叉工具链与 QEMU（例如 Ubuntu/Debian 下安装 `gcc-riscv64-linux-gnu` 与 `qemu-user`）：

```bash
# 将生成的汇编与 SysY 运行时库静态链接为 RISC-V 64 可执行文件
riscv64-linux-gnu-gcc -static demo.s runtime/sylib.c -o demo_riscv

# 使用 qemu-riscv64 运行
qemu-riscv64 ./demo_riscv
```

运行 `examples/demo.sy` 的预期输出为：

```text
10: 0 1 1 2 3 5 8 13 21 34
485
```

---

## 技术设计文档

各阶段的算法细节、数据结构设计以及开发过程中针对 **SCCP Lattice 震荡**、**GVN 全局变量 Load 替换安全性**、**SSA 反构关键边处理** 等问题的详细分析，请参阅 [docs/design.md](docs/design.md)。

---

## License

本项目采用 [MIT License](LICENSE) 开源协议。
