# SCons custom profile for minimal Desktop GUI Application export templates
# (Windows / macOS / Linux).
#
# References:
# - https://docs.godotengine.org/zh-cn/4.x/engine_details/development/compiling/optimizing_for_size.html
# - https://docs.godotengine.org/zh-cn/4.x/tutorials/ui/creating_applications.html
#
# Usage:
#   Windows: scons platform=windows target=template_release arch=x86_64 d3d12=yes profile=misc/profiles/desktop_app_min.py
#   Linux:   scons platform=linuxbsd target=template_release arch=x86_64 profile=misc/profiles/desktop_app_min.py
#   macOS:   scons platform=macos target=template_release arch=arm64 profile=misc/profiles/desktop_app_min.py
#            scons platform=macos target=template_release arch=x86_64 profile=misc/profiles/desktop_app_min.py

# ---------------------------------------------------------------------------
# 1. Size optimization & linking
# ---------------------------------------------------------------------------
desktop_app_edition = "yes"
optimize = "size"
lto = "full"
debug_symbols = "no"
deprecated = "no"
disable_exceptions = "yes"

# ---------------------------------------------------------------------------
# 2. Rendering: Compatibility, plus Direct3D 12 in Windows release builds
# ---------------------------------------------------------------------------
rendering_device = "no"
forward_plus_renderer = "no"
forward_mobile_renderer = "no"
vulkan = "no"
d3d12 = "no"
metal = "no"
opengl3 = "yes"
angle = "no"

# ---------------------------------------------------------------------------
# 3. Feature trimming: pure GUI (Control / CanvasItem) desktop app
# ---------------------------------------------------------------------------
disable_3d = "yes"
disable_2d = "yes"
disable_advanced_gui = "no"
disable_physics_2d = "yes"
disable_physics_3d = "yes"
disable_navigation_2d = "yes"
disable_navigation_3d = "yes"
disable_xr = "yes"

sdl = "no"
xaudio2 = "no"
minizip = "yes"
brotli = "yes"
graphite = "no"
# Override with `accesskit=yes` on the command line if screen reader support is needed.
accesskit = "no"

# ---------------------------------------------------------------------------
# 4. Module allowlist: disable all modules by default and enable only what
# desktop GUI applications actually need.
# ---------------------------------------------------------------------------
modules_enabled_by_default = "no"

# Scripting & UI typography (CJK / RTL / emoji / crisp HiDPI SVG & MSDF fonts)
module_gdscript_enabled = "yes"
module_freetype_enabled = "yes"
module_msdfgen_enabled = "yes"
module_svg_enabled = "yes"
module_text_server_adv_enabled = "yes"
module_text_server_fb_enabled = "no"

# Compile shaders when a RenderingDevice backend is enabled.
module_glslang_enabled = "yes"

# Common desktop image formats (PNG is built into drivers/png)
module_jpg_enabled = "yes"
module_webp_enabled = "yes"

# Networking, TLS/HTTPS, IPC, and archive I/O
module_mbedtls_enabled = "yes"
module_websocket_enabled = "yes"
module_jsonrpc_enabled = "yes"
module_zip_enabled = "yes"
