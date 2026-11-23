# NonetGrid · 数独填空

一款基于 **C++17 + Qt 6 Widgets** 的逻辑绘谜（Nonogram / 数独填空）桌面游戏，采用清晰的模块化分层架构，结合轻盈等距微缩建筑视觉、细腻动效交互与实时钢琴音效。

## 目录结构

详见 [架构说明](docs/ARCHITECTURE.md)：

- `src/app/`：应用入口与顶层窗口导航转场调度
- `src/core/`：领域模型（`model`）、约束求解器（`solver`）、状态机（`session`）、持久化存储（`storage`）
- `src/audio/`：零外部依赖的实时复音毛毡钢琴音频合成引擎（`PianoAudioEngine`）
- `src/theme/`：统一柔和色板、等距建筑绘制原语（`MonumentTheme`）与高 DPI 定制光标（`MonumentCursor`）
- `src/ui/`：互动背景与浅色鼠标交互层、立体浮雕棋盘与 3D 雕塑预览（`components`）、四章页面（`pages`）、规则与设置浮层（`overlays`）
- `tests/`：Qt Test 单元测试
- `scripts/`：一键构建、测试与启动脚本
- `out/`：构建与部署产物目录（`out/build/` 与 `out/dist/`，不纳入版本控制）

## 快速开始

- **直接启动**：运行已部署版本：
  ```powershell
  .\scripts\run.ps1
  ```
- **重新构建、测试并部署**（需先配置含 Qt 6、CMake、Ninja 的 Conda 环境及 MSVC 工具链）：
  ```powershell
  .\scripts\build.ps1
  ```
