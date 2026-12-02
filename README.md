# iGodot

iGodot 基于 Godot `4.8-rc` 构建，新增独立的 **微信小游戏（WeChat Mini Game）** 导出平台（`platform/wechat/`），提供从模板编译、运行时适配到编辑器一键导出与调试的完整链路。

## 核心特性

- **独立平台架构 (`platform/wechat/`)**：对上游 `platform/web/` 零侵入，C++ 平台层直接复用，JS 运行时与导出插件独立维护。
- **WXWebAssembly 与分包加载**：
  - 禁用 `SharedArrayBuffer`、`eval`/`new Function` 与动态链接，符合微信小游戏沙箱与审核规范。
  - 支持构建期预压缩 Brotli（`.wasm.br`）并自动拆分为独立分包（`subpackages/wasm/`），确保主包体积可控。
- **双模式资源加载（本地分包 / 远程 CDN）**：
  - 本地调试模式：`.pck` 输出至 `data/game.pck` 直接读取。
  - 线上 CDN 模式：自动按 MD5 重命名 `.pck` 输出至 `cdn/` 目录，运行时通过 `wx.downloadFile` 下载并缓存至 `wx.env.USER_DATA_PATH`。
- **微信小游戏运行时适配**：
  - **持久化存档 (`WXFS`)**：基于 `wx.getFileSystemManager()` 替代 `IDBFS`，持久化 `user://` 数据。
  - **音频驱动**：基于 `wx.createWebAudioContext()` 的 Sample Playback，内置前后台及音频中断自动暂停/恢复。
  - **显示与输入**：适配主屏 `wx.createCanvas()`、DPR/窗口缩放、多点触控、`wx.showKeyboard` 软键盘、剪贴板与前后台生命周期。
  - **网络**：`HTTPRequest` 对接 `wx.request`，`WebSocketPeer` 对接 `wx.connectSocket`。
- **编辑器一键导出与调试**：
  - 导出对话框新增 **WeChat Mini Game** 平台，自动生成 `game.json`、`project.config.json`、`game.js`、适配层与分包目录。
  - 支持配置微信开发者工具 CLI，一键导出并拉起微信开发者工具预览。

---

## 环境准备

- **SCons**（用于编译编辑器与导出模板）
- **Emscripten 6.0.1+**（编译 `platform=wechat` WASM 模板必需）
- **Brotli**（可选，推荐安装 `pip install brotli` 或系统 `brotli` 命令，用于将 `godot.wasm` 压缩为 `godot.wasm.br`）
- **微信开发者工具**（用于预览、真机调试与上传审核）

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

### 常用编译参数

| 参数 | 默认值 | 说明 |
| :--- | :--- | :--- |
| `initial_memory` | `32` | WASM 初始内存（MiB） |
| `maximum_memory` | `512` | WASM 最大内存上限（MiB，防止 iOS 真机 OOM） |
| `wasm_simd` | `no` | 是否开启 WASM SIMD（低版本微信客户端建议关闭） |
| `wasm_eh` | `no` | 是否开启 WASM Exception Handling（关闭以保证 iOS `WXWebAssembly` 兼容） |
| `brotli_wasm` | `yes` | 是否在模板打包阶段生成 `godot.wasm.br` |

---

## 导出与调试

1. 在项目设置中开启移动端纹理压缩：`Rendering > Textures > VRAM Compression > Import ETC2 ASTC`。
2. 打开 **Project > Export**，添加 **WeChat Mini Game** 导出预设，配置关键项：
   - `wechat/app_id`：微信小游戏 AppID（测试可用 `touristappid`）
   - `wechat/device_orientation`：屏幕方向（`portrait` / `landscape`）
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

---

## 许可证

本项目遵循 MIT 许可证，详见 [LICENSE.txt](LICENSE.txt)。
