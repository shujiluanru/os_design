# 内存管理模拟器

操作系统课程设计题目 2。使用 C++17、Qt Widgets 和 CMake 实现固定分区、可变分区、FIFO/LRU 页面置换及交互式可视化。

## 一、任务分析与三人分工

任务来源为《题目2：内存管理模拟器-任务书》和分组要求。系统按三个独立的功能模块组织。

| 成员 | 负责目录 | 主要任务 | 独立验证 |
| --- | --- | --- | --- |
| 任务 1 | `physical/` | 固定分区、可变分区、首次适应、最佳适应、分配和回收、碎片统计 | `physical_tests` |
| 任务 2 | `virtual/` | 页表、物理块、FIFO、LRU、缺页中断与置换、修改位及写回统计 | `virtual_tests` |
| 任务 3 | `app/` | GUI、参数设置、色块与页表、动画、帮助菜单、两模块集成测试 | `gui_tests` |

### 任务 1：物理内存分配

**固定分区**在配置时预先确定每个分区的大小与首地址，分区总大小即内存容量。进程申请时按地址顺序寻找第一个大小足够且空闲的分区，整个分区归该进程占用。分区大小与进程实际申请大小之差为内部碎片。若无满足条件的分区，则返回分区不足。回收时恢复该分区的空闲状态，保持原有分区边界。

**可变分区**采用按起始地址升序组织的 `std::list` 空闲分区链，同时用 PID 记录已分配区。首次适应从链首寻找第一个足够大的块，最佳适应遍历空闲链并选择满足申请的最小块，同大小时优先低地址。分配从选中空闲块的低地址端切割，刚好匹配时直接移除链节点。回收时按地址插回空闲链，并检查前、后节点与回收区是否相邻，必要时合并。

FF 和 BF 的查找时间复杂度为 O(n)，n 为当前空闲分区数。回收时查找插入位置为 O(n)，相邻节点合并为 O(1)。系统使用 KiB 作为物理分区的地址和大小单位，并验证 PID 唯一性、正数申请及可用连续空间。外部碎片展示值定义为「空闲总量 − 最大连续空闲块」，可直观反映分散空间的大小。

### 任务 2：虚拟内存页面置换

模拟单个进程的页表。每个页表项维护页号、物理块号、有效位 V、修改位 M。物理块维护当前页号、装入时刻和最近访问时刻。空闲块优先使用，没有空闲块时按算法选择被换出页面。

- 命中时更新最近访问时刻，写访问将修改位设为 1，已有修改位在读命中时保留。
- 缺页时计入缺页次数，查找空闲块或选择牺牲页。FIFO 选择装入时间最早的页，LRU 选择最近访问时间最早的页。
- 换出时使旧页表项的 V 置 0、取消物理块映射，若 M 为 1 则记录一次模拟磁盘写回。载入新页并更新对应页表项。
- 缺页率 = 缺页次数 / 总访问次数。初始值为 0，首次装入也计为缺页。

页表使用 `std::map`，物理块使用 `std::vector`。命中查表复杂度为 O(log p)，置换扫描复杂度为 O(f)，p 为已访问的不同页面数，f 为物理块数。页面大小以字节 B 为单位，用于计算页号和物理块对应的地址范围、物理内存总容量。每一访问以页号和读/写类型为输入，模拟置换过程及脏页写回。

### 任务 3：可视化与系统集成

- 物理内存界面支持配置固定分区大小、可变分区总容量、FF/BF 算法、PID 分配与回收。按比例绘制物理分区色块，同时显示分区明细和内部/外部碎片统计。
- 虚拟内存界面支持设置物理块数、页面大小、FIFO/LRU 及页面访问序列。显示页表、物理块占用、地址范围、命中次数和缺页率统计。缺页处理时突出显示空闲块或将被换出的物理块，动画结束后更新页表和载入的页面。
- 通过两个标签页切换物理内存和虚拟内存实验，各实验保存独立状态。动画使用 Qt 的 `QTimer` 定时推进，支持单步、自动运行和暂停。载入新参数后重新开始实验。
- 帮助菜单包含开发者信息、功能特色和操作说明。内置碎片、缺页率测试实验，并可运行 GUI 集成测试。

## 二、架构与目录

```text
memory_manager/
├── CMakeLists.txt                  # 根构建入口，由集成人员协调维护
├── physical/                       # 任务 1
│   ├── CMakeLists.txt
│   ├── include/physical/physical_memory.hpp
│   ├── src/physical_memory.cpp
│   └── tests/physical_tests.cpp
├── virtual/                        # 任务 2
│   ├── CMakeLists.txt
│   ├── include/vm/pager.hpp
│   ├── src/pager.cpp
│   └── tests/virtual_tests.cpp
└── app/                            # 任务 3
    ├── CMakeLists.txt
    ├── main.cpp
    ├── physical_panel.hpp / .cpp
    ├── virtual_panel.hpp / .cpp
    └── tests/gui_tests.cpp
```

```mermaid
flowchart TD
    A[Qt 主窗口] --> B[物理内存面板]
    A --> C[虚拟内存面板]
    B --> D[physical_memory 静态库]
    C --> E[virtual_memory 静态库]
    D --> F[固定分区 / 空闲分区链]
    E --> G[页表 / 物理块 / FIFO / LRU]
```

两个算法库只依赖 C++ 标准库，互相没有包含、链接或运行时依赖。界面以公开接口调用算法库，读取结果和状态后自行绘制。物理内存和虚拟内存以两种独立模拟模式呈现，因此各模块可以并行修改与测试。

### 公共接口约定

| 模块 | 接口 | 用途 |
| --- | --- | --- |
| `physical::Memory` | `configureFixed(sizes)` / `configureVariable(capacity)` | 配置并重置实验 |
| `physical::Memory` | `allocate(pid, requested, fit)` / `release(pid)` | 执行操作，返回 `Result` 枚举 |
| `physical::Memory` | `snapshot()` / `statistics()` | 读取按物理地址排序的分区及统计 |
| `vm::Pager` | `reset(frames, pageSize, algorithm)` | 配置并清空虚拟内存状态 |
| `vm::Pager` | `access({page, write})` | 执行一次访问，返回命中/缺页、物理块、被换出页与写回信息 |
| `vm::Pager` | `frames()` / `pageTable()` / `statistics()` | 读取只读映射和统计 |

界面只通过上述接口获取状态。页号和物理块号从 0 开始，PID 从 1 开始。固定分区大小、可变分区大小以 KiB 为单位，虚拟页面大小以 B 为单位。接口中的错误枚举、状态结构与函数签名修改前，由相应算法成员和集成人员共同确认。

## 三、开发环境与运行

任务书的原文是「操作系统自选（Linux内核系统皆可）」。这里的 Linux 内核系统是指开发与运行应该采用基于 Linux 内核的操作系统，例如 Ubuntu、Debian 或 Fedora。建议统一使用 Ubuntu 22.04/24.04 开发与答辩，可在实体机或虚拟机上运行。

本项目是运行在 Linux 用户空间中的 C++/Qt 图形应用，内部模拟内存管理算法。课程目标无需修改 Linux 内核源码、编写内核模块或操作真实物理内存。Windows 原生环境使用 NT 内核，WSL2 则运行 Linux 内核。若准备以 WSL2 为最终演示环境，请向指导老师确认是否认可。

### Ubuntu 虚拟机完整启动步骤

以下命令在 Ubuntu 桌面虚拟机的终端中执行。首次运行需要联网安装依赖。

**1. 安装 Git、C++ 编译器、CMake、Qt 和中文字体。**

```bash
sudo apt update
sudo apt install -y git build-essential cmake qt6-base-dev fonts-noto-cjk
```

同时兼容 Qt 5.15，可将 `qt6-base-dev` 替换为 `qtbase5-dev`。

**2. 克隆仓库并进入项目目录。**

```bash
git clone https://github.com/shujiluanru/os_design.git memory_manager
cd memory_manager
```

默认克隆的是公共 `main` 分支。开发个人模块时，先切换到对应功能分支，例如任务 1 执行 `git switch --track origin/feature/physical-memory`。如果已经克隆过项目，直接进入现有项目目录并更新对应分支。

**3. 配置并编译完整应用。**

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
```

**4. 运行三个测试模块并启动图形界面。**

```bash
ctest --test-dir build --output-on-failure
./build/app/memory_manager
```

编译完成的可执行文件位于 `build/app/memory_manager`。以后修改代码或拉取新提交后，在项目根目录重新执行 `cmake --build build --parallel`，即可再次启动。GUI 需要在具有图形桌面的 Linux 环境中运行。

### Windows 临时开发与启动

采用 Windows 进行临时开发时，可以使用 Qt Creator 的 MinGW/Qt 6 Kit 打开根目录 `CMakeLists.txt`，选择对应的 Kit 完成配置，点击构建并运行 `memory_manager` 目标。若用命令行构建，需要把匹配当前 Qt 版本的 C++ 编译器放入 PATH，并通过 `CMAKE_PREFIX_PATH` 指向 Qt 安装目录。构建成功后运行生成的 `memory_manager.exe`。最终验收建议在 Linux 环境重新构建和演示。

### 算法成员独立构建

不安装 Qt 也可构建及测试两个核心算法。任务 1 和任务 2 可以各自选择对应目标，独立调试。

```bash
cmake -S . -B build-core -DBUILD_GUI=OFF
cmake --build build-core --target physical_tests
ctest --test-dir build-core -R physical_tests --output-on-failure

cmake --build build-core --target virtual_tests
ctest --test-dir build-core -R virtual_tests --output-on-failure
```

## 四、实验验收与预期结果

| 测试 | 操作 | 预期 |
| --- | --- | --- |
| 固定分区、内部碎片 | 预定义 128、256、128 KiB，P1 申请 100 KiB、P2 申请 128 KiB | P1 占 128 KiB、P2 占 256 KiB，内部碎片共 156 KiB |
| 固定分区不足 | 接上例，P3 申请 150 KiB | 分配失败，剩下的 128 KiB 分区无法满足申请 |
| 外部碎片 | 点击物理内存的「碎片示例」，P5 申请 30 KiB | 空闲 60 KiB，最大块 20 KiB，申请失败 |
| 碎片合并 | 接上例，回收 P2，再分配 P5（30 KiB） | 两侧空闲区与 P2 合并成 60 KiB 连续空间，P5 分配成功 |
| 首次/最佳适应比较 | 容量 160 KiB，依次分配 60、10、30、60 KiB；回收 P1、P3，再申请 25 KiB | FF 从地址 0 分配，BF 从地址 70 分配 |
| FIFO/LRU 比较 | 3 个物理块，序列 `7 0 1 2 0 3 0 4 2 3 0 3 2` | FIFO 缺页 10 次（76.92%），LRU 缺页 9 次（69.23%） |
| 算法差异与修改位 | 3 个物理块，序列 `1W 2 3 1 4` | FIFO 换出页 1 并写回，LRU 换出页 2；均缺页 4 次 |
| 高缺页率 | 点击虚拟内存的「高缺页率示例」并运行 | 1 个物理块，访问 6 页，缺页率 100%，置换 5 次、写回 5 次 |

自动化测试分别验证分区覆盖、分配失败、回收合并、页表与物理块双向映射、边界输入、置换结果以及 GUI 的分区示例和高缺页率动画。

## 五、Git 协作与文件夹责任

三人统一使用 [GitHub 仓库](https://github.com/shujiluanru/os_design)。公共 `main` 分支用于集成，每人使用自己的功能分支，三个分支均包含完整项目源码，以便在本地进行联合编译与测试。

### 各成员负责的目录

| 成员 | 个人远程分支 | 专属修改范围 | 主要文件 |
| --- | --- | --- | --- |
| 任务 1（物理内存） | `feature/physical-memory` | **`physical/`** 的全部文件 | `physical/include/physical/physical_memory.hpp`、`physical/src/physical_memory.cpp`、`physical/tests/physical_tests.cpp`、`physical/CMakeLists.txt` |
| 任务 2（虚拟内存） | `feature/virtual-memory` | **`virtual/`** 的全部文件 | `virtual/include/vm/pager.hpp`、`virtual/src/pager.cpp`、`virtual/tests/virtual_tests.cpp`、`virtual/CMakeLists.txt` |
| 任务 3（GUI 与集成） | `feature/gui` | **`app/`** 的全部文件 | `app/main.cpp`、`app/physical_panel.hpp`、`app/physical_panel.cpp`、`app/virtual_panel.hpp`、`app/virtual_panel.cpp`、`app/tests/gui_tests.cpp`、`app/CMakeLists.txt` |

项目根目录的 `README.md`、`CMakeLists.txt`、`.gitignore` 和 `.gitattributes` 由任务 3 成员协调维护。算法库的公共头文件归对应任务成员维护，若需要调整供 GUI 调用的接口，先与任务 3 成员确定签名及数据结构。各自负责模块内新增的源码、头文件和测试应放入对应目录。

### 首次下载与切换分支

团队负责人在 GitHub 仓库的 Settings / Collaborators 中邀请另两名成员并授予写权限。每人使用自己的账号，在 Ubuntu 虚拟机中克隆仓库并设置个人 Git 提交身份。

```bash
git clone https://github.com/shujiluanru/os_design.git memory_manager
cd memory_manager
git config user.name "你的用户名"
git config user.email "你的 Git 邮箱"
```

根据分工，选择下面的一条命令切换到自己的远程分支。

```bash
# 任务 1
git switch --track origin/feature/physical-memory

# 任务 2
git switch --track origin/feature/virtual-memory

# 任务 3
git switch --track origin/feature/gui
```

如已经存在对应的本地分支，直接执行 `git switch <分支名称>` 即可。

### 日常提交与合并

每天开始开发前，在个人分支上同步远程 `main`。例如任务 1 成员执行：

```bash
git status
git fetch origin
git merge origin/main
```

完成开发及测试后，每人只暂存自己负责的目录，并推送自己的功能分支。

```bash
# 任务 1
git add physical/
git commit -m "Improve physical partition allocation"
git push origin feature/physical-memory

# 任务 2
git add virtual/
git commit -m "Improve page replacement simulation"
git push origin feature/virtual-memory

# 任务 3
git add app/
git commit -m "Improve GUI and integration"
git push origin feature/gui
```

任务 3 修改公共构建配置或项目说明时，可以一并暂存实际改动的根目录文件。每个功能分支通过测试后，在 GitHub 发起 Pull Request 合入 `main`。合并后其他成员可继续将最新 `main` 同步到个人分支，取得最新算法接口和界面功能。构建产物和 IDE 本地设置已通过 `.gitignore` 排除。
