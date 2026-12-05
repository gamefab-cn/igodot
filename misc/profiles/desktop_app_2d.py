# SCons custom profile for Desktop 2D / Rich Media Application export templates
# (Windows / macOS / Linux).
#
# Suitable for desktop tools that need 2D canvas nodes (Node2D, Sprite2D,
# Line2D, Camera2D, SubViewport 2D drawing) and audio playback (Ogg/Vorbis/MP3)
# in addition to full Control/GUI widgets, while still stripping 3D, physics,
# navigation, XR, and heavy RenderingDevice backends.
#
# References:
# - https://docs.godotengine.org/zh-cn/4.x/engine_details/development/compiling/optimizing_for_size.html
# - https://docs.godotengine.org/zh-cn/4.x/tutorials/ui/creating_applications.html
#
# Usage:
#   Windows: scons platform=windows target=template_release arch=x86_64 profile=misc/profiles/desktop_app_2d.py
#   Linux:   scons platform=linuxbsd target=template_release arch=x86_64 profile=misc/profiles/desktop_app_2d.py
#   macOS:   scons platform=macos target=template_release arch=arm64 profile=misc/profiles/desktop_app_2d.py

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
# 2. Rendering: Compatibility (OpenGL 3) only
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
# 3. Feature trimming: GUI + 2D Canvas (no 3D / physics / navigation / XR)
# ---------------------------------------------------------------------------
disable_3d = "yes"
disable_2d = "no"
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
accesskit = "no"

# ---------------------------------------------------------------------------
# 4. Module allowlist: GUI + 2D image & audio formats + networking
# ---------------------------------------------------------------------------
modules_enabled_by_default = "no"

# Scripting & UI typography
module_gdscript_enabled = "yes"
module_freetype_enabled = "yes"
module_msdfgen_enabled = "yes"
module_svg_enabled = "yes"
module_text_server_adv_enabled = "yes"
module_text_server_fb_enabled = "no"

# Common desktop image formats (PNG is built into drivers/png)
module_bmp_enabled = "yes"
module_jpg_enabled = "yes"
module_webp_enabled = "yes"

# Lightweight audio playback (UI feedback, notification sounds, media preview)
module_ogg_enabled = "yes"
module_vorbis_enabled = "yes"
module_mp3_enabled = "yes"

# Networking, TLS/HTTPS, IPC, and archive I/O
module_mbedtls_enabled = "yes"
module_websocket_enabled = "yes"
module_jsonrpc_enabled = "yes"
module_zip_enabled = "yes"
