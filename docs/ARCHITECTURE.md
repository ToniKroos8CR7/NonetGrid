# NonetGrid 架构说明

## 目录规划

```text
NonetGrid/
├── CMakeLists.txt              # 构建脚本（Core 静态库、GUI 主程序、单元测试与部署）
├── CMakePresets.json           # CMake 预设（输出至 out/build 与 out/dist）
├── docs/
│   └── ARCHITECTURE.md         # 项目架构文档
├── scripts/
│   ├── build.ps1               # 一键配置、编译、测试与打包部署脚本（自动探测 Conda/VS）
│   └── run.ps1                 # 启动已部署应用脚本
├── src/
│   ├── app/                    # 应用入口与顶层窗口导航调度（含方向转场与全局指针交互）
│   ├── audio/                  # 基于 Windows waveOut 的实时复音毛毡钢琴合成器（PianoAudioEngine）
│   ├── net/                    # 联机：局域网协议/发现（LanProtocol/LanDiscovery）、在线对局（OnlinePeer）、
│   │                           # 统一对局状态机（RaceFlow，在线与局域网共用）与战绩榜客户端（OnlineApi/ProfileStore）
│   ├── core/
│   │   ├── model/              # 领域模型（Puzzle）、12 道唯一解关卡库（PuzzleLibrary）与 .ngmap 编解码（MapDocument）
│   │   ├── solver/             # 约束传播 + 回溯求解与唯一解验证器（NonogramSolver）
│   │   ├── session/            # 棋盘交互状态机与撤销/重做/自动标×/提示（GameSession）
│   │   └── storage/            # 通关纪录与偏好（ProgressStore）、外部关卡文件夹 exmaps/（CustomMapStore）
│   ├── theme/                  # 统一色盘、等距建筑原语、线性图标（MonumentTheme）与定制光标（MonumentCursor）
│   └── ui/
│       ├── components/         # 交互背景、涟漪层、拱门卡片、按钮、滑块切换、棋盘、3D 雕塑预览与地图编辑画布
│       ├── overlays/           # 规则指引浮层与偏好设置浮层（含装饰动效与钢琴音效开关）
│       └── pages/              # 首页机关、浮岛章节页、关卡选择页、对局页、自定义关卡页、导入关卡页与局域网对战大厅
├── tests/
│   └── tst_nonogram.cpp        # Qt Test 单元测试
└── out/                        # 构建与发布产物输出目录（不纳入版本控制）
    ├── build/                  # CMake/Ninja 中间产物与开发期可执行文件
    └── dist/                   # 独立绿色运行包（含 Qt6 运行时与插件）
```
