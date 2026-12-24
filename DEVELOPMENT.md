# NonetGrid 开发文档

这份文档面向想读代码、改代码或部署服务端的开发者。玩法、模式与下载见 [README.md](README.md)。

## 技术栈

| 部分 | 说明 |
|---|---|
| 客户端 | C++17；Qt 6.5 及以上（开发时用 6.11.1）；Qt Widgets 与 Qt Network 两个模块 |
| 音频 | 直接调用 Windows waveOut（链接 `winmm`），合成钢琴音色，无第三方音频库 |
| 构建 | CMake 3.19+，Ninja；仓库脚本按 MSVC 工具链查找，也可用 MinGW 通过 CMake 构建 |
| 服务端 | Node.js 24，单进程；使用内置的 `node:sqlite`；systemd 托管 |
| 存储 | 客户端用 `.ngmap` 文件与 `QSettings`；服务端用 SQLite（WAL 模式） |

工程版本号在 `CMakeLists.txt` 里，目前是 2.1.0。

## 目录结构

```text
NonetGrid/
├── CMakeLists.txt              # 构建目标定义
├── CMakePresets.json           # 预设配置
├── README.md                   # 面向玩家的说明
├── DEVELOPMENT.md              # 本文件
├── docs/
│   └── project-tree.png        # 项目文件树示意
├── resources/                  # 图标与关卡图片
├── scripts/
│   ├── build.ps1               # 配置、编译、测试与打包
│   └── run.ps1                 # 启动已打包的程序
├── src/
│   ├── app/                    # 入口、主窗口与导航
│   ├── audio/                  # waveOut 钢琴音源
│   ├── core/
│   │   ├── model/              # 题目、关卡库与 .ngmap 读写
│   │   ├── solver/             # 求解与唯一解校验
│   │   ├── generator/          # 随机关卡生成
│   │   ├── session/            # 对局状态、撤销与提示
│   │   └── storage/            # 进度、外部地图
│   ├── net/                    # 局域网、在线对战与 RaceFlow
│   ├── theme/                  # 色盘、绘制原语与光标
│   └── ui/                     # 页面、组件与浮层
├── tests/
│   └── tst_nonogram.cpp        # Qt Test 用例
├── tools/
│   └── export_puzzles.cpp      # 内置题目导出工具
└── out/                        # 构建与打包产物（不纳入版本控制）
    ├── build/
    └── dist/
```

![项目文件树](docs/project-tree.png)

## 架构

工程分三层，依赖单向，只允许上层调用下层。

| 目录 | 内容 | 依赖 |
|---|---|---|
| `src/ui`、`src/app`、`src/theme`、`src/audio` | 窗口与路由、页面组件、主题绘制、音效 | 核心与网络模块 |
| `src/net` | 局域网发现与直连、在线会话、战绩榜请求、对局状态机 | core、Qt6::Network |
| `src/core` | 题目、求解、生成、会话与存储 | 仅 Qt6::Core |

核心库可以脱离界面编译与测试，测试程序和导出工具直接链接它。`src/core/model` 定义 `Puzzle`、`PuzzleLibrary` 与 `MapDocument`；`src/core/solver` 是求解器 `NonogramSolver`；`src/core/generator` 是 `RandomPuzzleGenerator`；`src/core/session` 的 `GameSession` 维护棋盘、撤销栈与提示；`src/core/storage` 管进度与外部地图。

### 求解器

`NonogramSolver` 提供四个接口：`lineCandidates` 生成一条线的全部合法排列，`solve` 返回至多若干个体解，`countSolutions` 统计解数（带上限），`hasUniqueSolution` 以 2 为上限判断唯一性。

求解过程：

1. 按提示枚举每行、每列的候选排列。
2. 行列候选互相筛选，丢掉与已知格冲突的排列；某个位置在所有剩余候选里取值一致时，把它写进棋盘，反复执行到稳定。
3. 挑候选数最少的一条线展开，逐个候选复制棋盘与候选表后递归。
4. 解数到达上限就停止。默认上限为 2，因此只需要区分零个、一个和多个。

### 随机关卡生成

`RandomPuzzleGenerator` 从满盘开始随机挖格，填充率目标为 46% 到 63%。每挖一格检查黑格四连通与唯一解，两项都通过才保留。最多三轮、每张图 700 毫秒的预算。到达目标后随机做八种旋转翻转之一，并与十二道内置题逐一比较，形状相同就重新生成；最多尝试 16 次，随后使用阶梯图案兜底。

关卡编号取图案内容的 SHA-256 前十六位，联机时两端各自生成后靠编号确认是同一道题。生成耗时（一次执行，四种尺寸各五次）大致为：8×8 约 1 毫秒，10×10 约 2 毫秒，15×15 约 25 毫秒，20×20 约 250 毫秒。耗时主要来自反复调用求解器。

### 对局状态机

`src/net/RaceFlow` 是局域网与在线对战共用的对局状态机。阶段有六个：`Idle`、`WaitingOpponent`、`Ready`、`Countdown`、`Racing`、`Settled`。两个页面各持有自己的 `RaceFlow`，网络回调只调用它的事件，页面只从它读取阶段、结果与结束原因。

- `opponentJoined`、`countdownStarted`、`raceStarted` 推进阶段。
- `localFinished` 记录本地用时；`remoteFinished` 收到对方用时。本地已记录用时则比较双方用时，本地仍在解题则立即按对手先完成结算。
- `localSurrender`、`remoteSurrender`、`opponentLeft` 处理投降与离开；`settleFromServer` 接收服务端结果，在已结算时直接返回。
- `Settled` 是终态，`titleText` 与 `noteText` 把结果映射成界面文字。

### 联机协议

局域网与在线都使用按行分隔的 JSON 帧，字段为 `t`（消息类型）与 `v`（协议版本），负载直接放在对象顶层，单帧上限 64 KB。

局域网模式：

- UDP 11452 广播与发现房间；TCP 11451 由房主监听，房客直连。
- 帧类型包括 `hello`、`welcome`、`start`（携带题目与倒计时）、`finish`（携带用时与提示次数）、`progress`、`surrender`、`peer-left`。

在线模式连到 `boardbuddy.cn:11451`：

- 客户端发送 `identify`、`room-list`、`room-create`、`room-join`、`room-leave`、`ready`、`progress`、`finish`、`surrender`、`rename`、`ping`。
- 服务端发送 `welcome`、`identified`、`room-created`、`room-joined`、`peer-joined`、`room-state`、`start`、`peer-progress`、`peer-finished`、`peer-left`、`result`、`error`。

对局过程中两端同步完成百分比与完成时间，棋盘由同一道题在本地生成。服务端用自己记录的 `serverMs`（从开赛起的毫秒数）裁定；双方都完成时用时短者获胜，投降、掉线按弃权处理，已完成的一方保留成绩。战绩榜只取每位玩家在对应难度下的最快时间（`MIN(ms)`）。
联机用到的 Qt 类：

| 用途 | 类 |
|---|---|
| 对局连接与监听 | `QTcpSocket`、`QTcpServer` |
| 局域网广播与发现 | `QUdpSocket` |
| 战绩榜请求 | `QNetworkAccessManager`、`QNetworkRequest`、`QNetworkReply` |
| 榜单地址与查询参数 | `QUrl`、`QUrlQuery` |
| 地址解析与本机 IP | `QHostAddress`、`QNetworkInterface` |


### 数据与存储

- `.ngmap` 是 UTF-8 JSON，包含 `format`、`version`、`title`、`difficulty`、`size`、`rows` 六个字段；`rows` 用 `#`、`X`、`1` 表示方块，用 `.`、`0`、空格表示空白。
- 外部地图放在程序目录下的 `exmaps/`，由 `CustomMapStore` 扫描与导入。
- 单机进度由 `ProgressStore` 写入 `QSettings`；在线身份与昵称由 `ProfileStore` 写入 `QSettings`（组织名 NonetGrid）。
- 服务端数据库 `matches.db` 有 `players` 与 `matches` 两张表，索引覆盖完成时间以及主客玩家。

## 构建

### 构建目标

| 目标 | 类型 | 内容 |
|---|---|---|
| `nonetgrid_core` | 静态库 | 题目、求解、生成、对局与存储，只链接 Qt6::Core |
| `NonetGrid` | 图形程序 | 界面、主题、音效与联机页面 |
| `nonetgrid_puzzles` | 命令行 | 把内置题目导出成 `.ngmap` |
| `nonetgrid_tests` | 测试 | 20 个 Qt Test 用例，链接核心库与网络模块 |

### 脚本构建

`scripts/build.ps1` 依次做这些事：

1. 找到包含 Qt6 的 Conda 环境（显式参数、`CONDA_PREFIX` 或 `%USERPROFILE%\.conda\envs\nonetgrid`）。
2. 用 `vswhere` 找到 Visual Studio 的 `vcvars64.bat` 并进入其环境。
3. 用 CMake + Ninja 配置 Release 构建，执行编译、`ctest` 与安装，输出到 `out/dist`。
4. 写入 `qt.conf`，并用 `dumpbin /dependents` 递归复制依赖的 DLL。

`scripts/run.ps1` 启动 `out/dist/bin/NonetGrid.exe`，文件存在时直接运行，否则先调用构建脚本。

手动构建：

```powershell
cmake -S . -B out/build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=<Qt 安装目录>
cmake --build out/build --parallel
ctest --test-dir out/build --output-on-failure
```

导出内置题目：`nonetgrid_puzzles.exe <输出目录>`，每个题目写成一个 `.ngmap` 文件。

## 测试

测试在 `tests/tst_nonogram.cpp`，使用 Qt Test，共 20 个用例。测试程序链接 `nonetgrid_core`、Qt6::Test 与 Qt6::Network，在命令行即可运行。

覆盖范围：

- 提示计算、求解器的零个/一个/多个解、内置关卡唯一性。
- 随机关卡合法、唯一、与内置题形状不同。
- 对局涂色、撤销重做、提示纠错、自动标叉及回退。
- 进度读写与进行中恢复；地图读写往返、损坏文件拒绝、缺字段容错；地图目录导入与去重。
- 协议帧往返与坏数据；局域网回环端口完成握手、发题与结算；在线地址解析与会话；状态机各阶段跳转与终态保护。

运行：`ctest --test-dir out/build --output-on-failure`，或直接执行 `out/build/nonetgrid_tests.exe`。

## 服务端

线上服务地址是 `boardbuddy.cn`。客户端默认连接 TCP `11451`；HTTP 接口在 `https://boardbuddy.cn/nonetgrid/api/v1`；WebSocket 监听 `127.0.0.1:11460`，留给后续 WSS 部署。

部署目录 `/opt/nonetgrid/current`，源码在 `src/`：`main.js` 处理连接与调度，`rooms.js` 管理房间与结算，`store.js` 管理 SQLite，`api.js` 提供 HTTP 接口，`protocol.js` 负责帧编解码，`puzzles.js` 读取题目，`identity.js` 处理昵称与令牌。数据目录 `data/` 存放 `matches.db` 与 `puzzles/` 下的 `.ngmap`。

systemd 单元 `nonetgrid` 使用 `/usr/local/bin/node src/main.js` 启动，设置 `Restart=always` 和 `MemoryMax=256M`。环境变量 `NG_TCP_HOST`、`NG_TCP_PORT`、`NG_WS_HOST`、`NG_WS_PORT`、`NG_API_HOST`、`NG_API_PORT`、`NG_DB`、`NG_PUZZLES`、`NG_COUNTDOWN_MS` 可在单元文件里调整。

限制与回收：最多 500 个连接、每个 IP 8 个连接、200 个房间；空闲连接 2 分钟断开，空房 10 分钟回收，对局 30 分钟回收；每 30 秒执行一次清理。

HTTP 接口（只接受 GET）：

| 路径 | 返回 |
|---|---|
| `/api/v1/health` | 运行时长、房间数、连接数、题目数与数据库计数 |
| `/api/v1/puzzles` | 各难度题目数量 |
| `/api/v1/leaderboard?difficulty=<级别>&limit=<数量>` | 该难度下按最快时间排序的榜单 |

更新题库时，把新的 `.ngmap` 复制到 `data/puzzles/`，向服务进程发送 `SIGHUP` 重新读取：`sudo kill -HUP $(systemctl show -p MainPID --value nonetgrid)`。

实测资源：在 4 核、3.7 GB 内存的主机上，Node 进程常驻内存约 35 MB，启动以来峰值约 62 MB，运行 12 天累计 CPU 约 13 秒，数据库文件不足 200 KB。

## 代码入口

| 文件 | 作用 |
|---|---|
| `src/app/MainWindow.cpp` | 页面路由、转场与全局状态 |
| `src/core/solver/NonogramSolver.cpp` | 约束传播与回溯计数 |
| `src/core/generator/RandomPuzzleGenerator.cpp` | 随机关卡生成与去重 |
| `src/core/session/GameSession.cpp` | 对局状态、撤销、提示与自动标叉 |
| `src/net/RaceFlow.cpp` | 对局状态机与结果表 |
| `src/net/LanPeer.cpp`、`src/net/OnlinePeer.cpp` | 两种联机的连接与消息 |
| `src/ui/pages/GamePage.cpp` | 棋盘界面与对手进度条 |
