# iGodot

iGodot 基于 Godot `4.8-rc` 构建，新增独立的 **微信小游戏（WeChat Mini Game）**（`platform/wechat/`）与 **抖音小游戏（Douyin Mini Game）**（`platform/douyin/`）导出平台，提供从模板编译、运行时适配到编辑器一键导出与调试的完整链路。

## 核心特性

- **独立平台架构 (`platform/wechat/`、`platform/douyin/`)**：对上游 `platform/web/` 零侵入，C++ 平台层直接复用，各小游戏平台的 JS 运行时与导出插件独立维护。
- **WXWebAssembly / TTWebAssembly 与分包加载**：
  - 禁用 `SharedArrayBuffer`、`eval`/`new Function` 与动态链接，符合微信 / 抖音小游戏沙箱与审核规范。
  - 支持构建期预压缩 Brotli（`.wasm.br`）并自动拆分为独立分包（`subpackages/wasm/`），确保主包体积可控（抖音 `game.json` 自动使用驼峰字段 `subPackages`）。
- **双模式资源加载（本地分包 / 远程 CDN）**：
  - 本地分包模式：输出符合微信 / 抖音文件后缀白名单的 `subpackages/data/game.pck.bin` 独立分包（避免主包超 4 MiB 与 `.pck` 读取受限，运行时统一挂载为 `game.pck`）。
  - 线上 CDN 模式：自动按 MD5 重命名 `.pck` 输出至 `cdn/` 目录，运行时通过 `wx.downloadFile` / `tt.downloadFile` 下载并缓存至 `USER_DATA_PATH`。
- **小游戏运行时适配**：
  - **持久化存档 (`WXFS` / `TTFS`)**：基于 `wx.getFileSystemManager()` / `tt.getFileSystemManager()` 替代 `IDBFS`，持久化 `user://` 数据。
  - **音频驱动**：微信基于 `wx.createWebAudioContext()`、抖音基于 `tt.getAudioContext()` 的 Sample Playback，内置前后台及音频中断自动暂停/恢复。
  - **显示与输入**：适配主屏 `createCanvas()`、DPR/窗口缩放、多点触控、`showKeyboard` 软键盘、剪贴板与前后台生命周期。
  - **网络**：`HTTPRequest` 对接 `wx.request` / `tt.request`，`WebSocketPeer` 对接 `wx.connectSocket` / `tt.connectSocket`。
- **编辑器一键导出与调试**：
  - 导出对话框新增 **WeChat Mini Game** 与 **Douyin Mini Game** 平台，自动生成 `game.json`、`project.config.json`、`game.js`、适配层与分包目录。
  - 支持配置微信开发者工具 CLI 或抖音开发者工具 CLI（`tt-minigame-ide-cli` / `tmg`），一键导出并拉起开发者工具预览。
- **桌面应用发行版（Desktop App Edition，`desktop_app_edition=yes`）**：
  - 面向非游戏桌面 GUI 应用提供专用编辑器配置（默认 Compatibility 渲染器、内置隐藏 3D/物理干扰的 `desktop_app` 功能配置、新建项目自动开启低处理器模式与高 DPI/多窗口支持）以及 Windows / macOS / Linux 极致精简导出模板（`misc/profiles/desktop_app_*.py`），详见 [docs/desktop_app.md](docs/desktop_app.md)。

---

## 环境准备

- **SCons**（用于编译编辑器与导出模板）
- **Emscripten 6.0.1+**（编译 `platform=wechat` / `platform=douyin` WASM 模板必需）
- **Brotli**（可选，推荐安装 `pip install brotli` 或系统 `brotli` 命令，用于将 `godot.wasm` 压缩为 `godot.wasm.br`）
- **微信开发者工具** / **抖音开发者工具**（用于预览、真机调试与上传审核；抖音一键拉起需安装 `npm install -g tt-minigame-ide-cli`）

---

## 编译指南

### 1. 编译编辑器

```bash
# Linux
scons platform=linuxbsd target=editor

# macOS
scons platform=macos target=editor

# Windows
scons platform=windows target=editor
```

### 2. 编译微信小游戏导出模板

```bash
# Release 模板（推荐：2D 极致体积裁剪，目标 .wasm.br <= 4 MiB）
scons platform=wechat target=template_release profile=platform/wechat/profiles/wechat_2d_min.py

# Release 模板（轻量 3D 裁剪）
scons platform=wechat target=template_release profile=platform/wechat/profiles/wechat_3d_lite.py

# Debug 模板
scons platform=wechat target=template_debug
```

编译完成后，产物位于 `bin/wechat*.zip`。可将其重命名为 `wechat_release.zip` / `wechat_debug.zip` 放入导出模板目录，或在导出预设的**高级选项**中通过 `custom_template/release` / `custom_template/debug` 直接指定。

### 3. 编译抖音小游戏导出模板

```bash
# Release 模板（推荐：2D 极致体积裁剪，目标 .wasm.br <= 4 MiB）
scons platform=douyin target=template_release profile=platform/douyin/profiles/douyin_2d_min.py

# Release 模板（轻量 3D 裁剪）
scons platform=douyin target=template_release profile=platform/douyin/profiles/douyin_3d_lite.py

# Debug 模板
scons platform=douyin target=template_debug
```

编译完成后，产物位于 `bin/douyin*.zip`。可将其重命名为 `douyin_release.zip` / `douyin_debug.zip` 放入导出模板目录，或在导出预设的**高级选项**中通过 `custom_template/release` / `custom_template/debug` 直接指定。

### 4. 编译桌面应用发行版（Desktop App Edition）

```bash
# 桌面应用版编辑器（Windows / Linux / macOS）
scons platform=windows target=editor arch=x86_64 profile=misc/profiles/desktop_app_editor.py

# 精简桌面导出模板（纯 GUI 极致精简）
scons platform=windows target=template_release arch=x86_64 windows_subsystem=gui profile=misc/profiles/desktop_app_min.py

# 精简桌面导出模板（含 2D 画布与音频）
scons platform=windows target=template_release arch=x86_64 windows_subsystem=gui profile=misc/profiles/desktop_app_2d.py
```

完整的 Windows / macOS / Linux 编译命令、项目配置基线（`misc/templates/desktop_app/project.godot.template`）以及 CI 自动发布（`.github/workflows/release_desktop_app.yml`，推送 `desktop-v*` 标签触发）请参见 [docs/desktop_app.md](docs/desktop_app.md)。

### 常用编译参数

| 参数 | 默认值 | 说明 |
| :--- | :--- | :--- |
| `desktop_app_edition` | `no` | 是否开启桌面应用发行版默认行为（Compatibility 渲染器、低功耗/HiDPI 项目模板与 `desktop_app` 编辑器功能配置） |
| `initial_memory` | `32` | WASM 初始内存（MiB） |
| `maximum_memory` | `512` | WASM 最大内存上限（MiB，防止 iOS 真机 OOM） |
| `wasm_simd` | `no` | 是否开启 WASM SIMD（低版本小游戏客户端建议关闭） |
| `wasm_eh` | `no` | 是否开启 WASM Exception Handling（关闭以保证 iOS `WXWebAssembly`/`TTWebAssembly` 兼容） |
| `brotli_wasm` | `yes` | 是否在模板打包阶段生成 `godot.wasm.br` |

---

## 导出与调试

### 微信小游戏（WeChat Mini Game）

1. 在项目设置中开启移动端纹理压缩：`Rendering > Textures > VRAM Compression > Import ETC2 ASTC`。
2. 打开 **Project > Export**，添加 **WeChat Mini Game** 导出预设，配置关键项：
   - `wechat/app_id`：微信小游戏 AppID（测试可用 `touristappid`）
   - `wechat/device_orientation`：屏幕方向（`portrait` / `landscape` / `landscapeLeft` / `landscapeRight`）
   - `wechat/wasm_in_subpackage`：是否将 WASM 放入独立分包（默认开启）
   - `wechat/use_brotli_wasm`：是否使用 `.wasm.br`（默认开启）
   - `wechat/pck_load_mode`：`local_subpackage`（本地调试）或 `remote_cdn`（远程 CDN，需填写 `wechat/cdn_base_url`）
3. 导出目标选择输出目录中的 `game.json`，导出后的工程结构如下：

```text
<export_dir>/
├── game.json                     # 微信小游戏配置（方向、分包、网络超时）
├── project.config.json           # 微信开发者工具工程配置
├── game.js                       # 启动入口
├── adapter/
│   ├── weapp-adapter.js          # DOM/BOM/Canvas 适配层
│   └── performance.js            # performance / TextEncoder / TextDecoder 垫片
├── godot.js                      # Emscripten + WeChat Engine 运行时
├── subpackages/
│   └── wasm/
│       ├── game.js               # 分包入口
│       └── godot.wasm.br         # Brotli 压缩 WASM
├── data/                         # local_subpackage 模式下的本地 .pck
└── cdn/                          # remote_cdn 模式下的哈希 .pck（部署到 CDN，不打入微信包）
```

4. **一键拉起微信开发者工具**：在 **Editor Settings > Export > WeChat > Devtools Cli Path** 中配置微信开发者工具 CLI 路径后，点击编辑器右上角运行图标即可自动导出并打开微信开发者工具。

### 抖音小游戏（Douyin Mini Game）

1. 在项目设置中开启移动端纹理压缩：`Rendering > Textures > VRAM Compression > Import ETC2 ASTC`。
2. 打开 **Project > Export**，添加 **Douyin Mini Game** 导出预设，配置关键项：
   - `douyin/app_id`：抖音小游戏 AppID（测试可用 `testappid`）
   - `douyin/device_orientation`：屏幕方向（`portrait` / `landscape`）
   - `douyin/enable_ios_high_performance_mode`：是否开启 iOS 高性能模式（基础库 3.43.0+）
   - `douyin/wasm_in_subpackage`：是否将 WASM 放入独立分包（默认开启，写入 `game.json` 的 `subPackages`）
   - `douyin/use_brotli_wasm`：是否使用 `.wasm.br`（默认开启，需基础库 3.7.0.0+ 支持 `TTWebAssembly`）
   - `douyin/pck_load_mode`：`local_subpackage`（本地调试，输出 `data/game.pck.bin`）或 `remote_cdn`（远程 CDN，需填写 `douyin/cdn_base_url`）
3. 导出目标选择输出目录中的 `game.json`，导出后的工程结构如下：

```text
<export_dir>/
├── game.json                     # 抖音小游戏配置（方向、iOS 高性能模式、subPackages、网络超时）
├── project.config.json           # 抖音开发者工具工程配置
├── game.js                       # 启动入口
├── adapter/
│   ├── tt-adapter.js             # DOM/BOM/Canvas 适配层（tt.*）
│   └── performance.js            # performance / TextEncoder / TextDecoder 垫片
├── godot.js                      # Emscripten + Douyin Engine 运行时（TTWebAssembly）
├── subpackages/
│   └── wasm/
│       ├── game.js               # 分包入口
│       └── godot.wasm.br         # Brotli 压缩 WASM
├── data/                         # local_subpackage 模式下的本地 game.pck.bin
└── cdn/                          # remote_cdn 模式下的哈希 .pck（部署到 CDN，不打入抖音包）
```

4. **一键拉起抖音开发者工具**：安装抖音小游戏命令行工具 `npm install -g tt-minigame-ide-cli` 后，在 **Editor Settings > Export > Douyin > Devtools Cli Path** 中配置 `tmg`（Windows 为 `tmg.cmd`）路径，点击编辑器右上角运行图标即可自动导出并打开抖音开发者工具。

---

## 许可证

本项目遵循 MIT 许可证，详见 [LICENSE.txt](LICENSE.txt)。
