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

## 自定义关卡与导入

- **自定义关卡**：首页 →「自定义关卡」→ 选择难度（棋盘尺寸随难度：8 / 10 / 15 / 20）→ 在空白画布上按住鼠标左键拖动，经过的格子切换方块 → 保存 / 导出 / 试玩。保存、导出和试玩前会检查行列提示是否对应唯一答案；空图案、无解或有多个解的图案都会被拒绝，并在画布下方说明原因。
- **导入关卡**：首页 →「导入关卡」→ 浏览已有外部关卡（难度、尺寸、是否通关、最佳用时），并导入新的 `.ngmap` 文件后直接开玩。
- 所有外部关卡（自制的与导入的）统一存放在可执行文件旁的 `exmaps/` 文件夹，不纳入版本控制。

`.ngmap` 为 UTF-8 JSON，可手工编辑与分享：

```json
{
    "format": "nonetgrid-map",
    "version": 1,
    "title": "星夜小屋",
    "difficulty": "medium",
    "size": 10,
    "rows": ["..........", "..####...."]
}
```

`rows` 的行数必须等于 `size`、每行长度也必须等于 `size`；`#` / `X` / `1` 表示方块，`.` / `0` / 空格表示空白，且至少需要一个方块。关卡 id 由图案内容哈希生成，因此同一个图案重复导入不会丢失通关纪录。

## 快速开始

- **直接启动**：运行已部署版本：
  ```powershell
  .\scripts\run.ps1
  ```
- **重新构建、测试并部署**（需先配置含 Qt 6、CMake、Ninja 的 Conda 环境及 MSVC 工具链）：
  ```powershell
  .\scripts\build.ps1
  ```
