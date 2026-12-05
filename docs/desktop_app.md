# iGodot 桌面应用发行版指南（Desktop App Edition）

**iGodot Desktop App Edition** 面向非游戏桌面 GUI 应用场景构建，综合参考 Godot 官方 [**为尺寸优化构建**](https://docs.godotengine.org/zh-cn/4.x/engine_details/development/compiling/optimizing_for_size.html#doc-optimizing-for-size) 与 [**创建应用程序**](https://docs.godotengine.org/zh-cn/4.x/tutorials/ui/creating_applications.html) 指南，提供从**桌面应用专用编辑器**到**极致精简桌面导出模板（Windows / macOS / Linux）**的完整工具链。

---

## 1. 发行版特性（`desktop_app_edition=yes`）

启用 SCons 参数 `desktop_app_edition=yes`（定义 `DESKTOP_APP_EDITION` 宏）编译的编辑器具备以下开箱即用特性（对标准版零侵入）：

1. **默认 Compatibility（OpenGL 3）渲染器**：项目管理器默认选择 `gl_compatibility`，适配核显/办公电脑、冷启动更快、显存更低；配合 `desktop_app_editor.py` 可直接移除 Vulkan/D3D12/Metal/Forward+/Mobile 后端，大幅缩小编辑器自身体积。
2. **新建项目自动写入桌面应用最佳实践**：
   - `application/run/low_processor_mode = true`（`sleep_usec = 6900`）——低处理器占用模式，空闲时近乎 0% CPU/GPU 占用。
   - `display/window/dpi/allow_hidpi = true` + `display/window/stretch/mode = "disabled"`——原生高 DPI 清晰排版，不做游戏式画面拉伸。
   - `display/window/subwindows/embed_subwindows = false`——原生独立多窗口与系统弹窗。
   - `physics/2d/physics_engine = "Dummy"`、`physics/3d/physics_engine = "Dummy"`——消除无谓的物理步进开销。
   - 默认窗口尺寸 `1280×800`、`gui/timers/tooltip_delay_sec = 0.3`。
3. **内置 `desktop_app` 编辑器功能配置（`EditorFeatureProfile`）**：
   - 首次启动自动生成并激活 `desktop_app.profile`，隐藏顶部 **3D 工作区** 以及创建节点对话框中的 `Node3D`、2D 物理、导航、`TileMap` 等游戏专有节点，聚焦 `Control` / `Window` / `CanvasItem` / `Script` 开发。
   - 如需恢复完整功能，可随时在 **Editor > Manage Editor Features** 中点击 **Clear** 或切换配置。

---

## 2. 内置 SCons 编译 Profiles

`misc/profiles/` 提供三套跨平台（Windows / macOS / Linux）配置：

| Profile | 目标 | 适用场景与裁剪策略 |
| :--- | :--- | :--- |
| [`misc/profiles/desktop_app_editor.py`](../misc/profiles/desktop_app_editor.py) | `target=editor` | **桌面应用版编辑器**：开启 `desktop_app_edition=yes`、`optimize=size`、`rendering_device=no`（仅 OpenGL 3），禁用 3D/VR/重型纹理压缩与游戏网络模块 |
| [`misc/profiles/desktop_app_min.py`](../misc/profiles/desktop_app_min.py) | `target=template_release` | **纯 GUI 桌面应用极致精简模板**：`optimize=size` + `lto=full` + `rendering_device=no` + `disable_3d=yes` + `disable_2d=yes` + `disable_physics_*=yes` + `disable_navigation_*=yes` + `disable_xr=yes` + `modules_enabled_by_default=no`，仅保留 GDScript、高级 GUI、FreeType/MSDF/SVG/TextServerAdvanced（中文/CJK/RTL/Emoji）、PNG/JPG/WebP、TLS/WebSocket/JSON-RPC/ZIP |
| [`misc/profiles/desktop_app_2d.py`](../misc/profiles/desktop_app_2d.py) | `target=template_release` | **桌面 2D/多媒体工具模板**：在 `desktop_app_min.py` 基础上保留 `Node2D`（`disable_2d=no`）、BMP 图片与 Ogg/Vorbis/MP3 音频解码，适合绘图软件、白板、流程图、媒体工具 |

---

## 3. 本地编译指南

### 3.1 编译桌面应用版编辑器

```bash
# Windows x86_64
scons platform=windows target=editor arch=x86_64 profile=misc/profiles/desktop_app_editor.py

# Linux x86_64
scons platform=linuxbsd target=editor arch=x86_64 profile=misc/profiles/desktop_app_editor.py
strip bin/godot.linuxbsd.editor.x86_64

# macOS Universal (arm64 + x86_64)
scons platform=macos target=editor arch=arm64 profile=misc/profiles/desktop_app_editor.py
scons platform=macos target=editor arch=x86_64 profile=misc/profiles/desktop_app_editor.py
lipo -create bin/godot.macos.editor.arm64 bin/godot.macos.editor.x86_64 -output bin/godot.macos.editor.universal
strip bin/godot.macos.editor.universal
```

### 3.2 编译精简桌面导出模板

```bash
# Windows x86_64（纯 GUI 极致精简）
scons platform=windows target=template_release arch=x86_64 windows_subsystem=gui profile=misc/profiles/desktop_app_min.py

# Linux x86_64
scons platform=linuxbsd target=template_release arch=x86_64 profile=misc/profiles/desktop_app_min.py
strip bin/godot.linuxbsd.template_release.x86_64

# macOS Universal（打包为标准导出模板 zip）
scons platform=macos target=template_release arch=arm64 profile=misc/profiles/desktop_app_min.py
scons platform=macos target=template_release arch=x86_64 profile=misc/profiles/desktop_app_min.py
lipo -create bin/godot.macos.template_release.arm64 bin/godot.macos.template_release.x86_64 -output bin/godot.macos.template_release.universal
strip bin/godot.macos.template_release.universal
cp -r misc/dist/macos_template.app /tmp/macos_template.app
mkdir -p /tmp/macos_template.app/Contents/MacOS
cp bin/godot.macos.template_release.universal /tmp/macos_template.app/Contents/MacOS/godot_macos_release.universal
chmod +x /tmp/macos_template.app/Contents/MacOS/godot_macos_release.universal
(cd /tmp && zip -q -9 -r macos_desktop_app_release.zip macos_template.app)
```

> 若项目需要 `Node2D` 画布或 Ogg/Vorbis/MP3 音频，将上述命令中的 `desktop_app_min.py` 替换为 `desktop_app_2d.py` 即可。

### 3.3 进阶体积优化参数（可按需命令行覆盖）

- **更激进体积优化**：追加 `optimize=size_extra`（Clang/GCC 下使用 `-Oz` 等策略）。
- **纯英文/拉丁界面进一步瘦身**：追加 `module_text_server_adv_enabled=no module_text_server_fb_enabled=yes`（移除 HarfBuzz 与 ICU 数据可再减少数 MiB）。
- **开启屏幕阅读器无障碍支持**：先运行 `python ./misc/scripts/install_accesskit.py`，再追加 `accesskit=yes`。
- **按类裁剪（`build_profile`）**：在编辑器 **Project > Tools > Engine Compilation Configuration Editor** 导出 `.build` 文件，编译时追加 `build_profile=/path/to/app.build`。
- **UPX 压缩提示**：Windows/Linux 二进制虽可用 `upx --best` 再压缩，但易触发杀软误报且增加内存占用，公开发行建议优先采用代码签名而非 UPX。

---

## 4. 桌面应用开发与原生集成要点

已有项目可参考 [`misc/templates/desktop_app/project.godot.template`](../misc/templates/desktop_app/project.godot.template) 同步项目设置，并结合以下桌面能力：

- **原生文件对话框**：`FileDialog.use_native_dialog = true` 或 `DisplayServer.file_dialog_show()`，调起 Windows / macOS / Linux（XDG Portal）原生文件选择器。
- **系统原生菜单栏**：`MenuBar` 勾选 `prefer_global_menu`（macOS 顶部全局菜单栏），或使用 `NativeMenu` API。
- **系统托盘图标**：添加 `StatusIndicator` 节点绑定 `PopupMenu`，支持最小化到托盘和托盘退出。
- **窗口尺寸限制与高 DPI**：通过 `get_window().min_size` / `max_size` 限制窗口范围，并根据 `DisplayServer.screen_get_scale()` 与 `content_scale_factor` 联动缩放。
- **系统深色/浅色主题自适应**：通过 `DisplayServer.is_dark_mode()` 与 `DisplayServer.get_accent_color()` 跟随系统外观。
- **单文件可执行分发**：在导出预设勾选 `Binary Format > Embed PCK`，将 `.pck` 直接嵌入可执行文件。
- **绿色便携模式**：在可执行文件同目录放置空文件 `_sc_`（或 `.sc`），将 `user://` 用户数据保存在程序目录内而非系统 AppData。

---

## 5. CI 自动发布与模板使用

本仓库提供独立工作流 [`.github/workflows/release_desktop_app.yml`](../.github/workflows/release_desktop_app.yml)：

- 推送 `desktop-v*` 标签（或在 GitHub Actions 手动触发 `workflow_dispatch`）即可自动构建并发布 Windows / Linux / macOS 的桌面应用版编辑器与精简 Release 导出模板。
- 在编辑器中使用精简模板：打开 **Project > Export** -> 添加对应桌面平台预设 -> 开启 **Advanced Options** -> 将 **Custom Template > Release** 指向下载或编译好的模板文件（`windows_desktop_app_release_x86_64.exe` / `linux_desktop_app_release_x86_64` / `macos_desktop_app_release.zip`）-> 勾选 **Embed PCK** -> 取消勾选 **Export With Debug** 即可导出。
