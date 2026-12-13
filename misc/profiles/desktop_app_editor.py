# SCons custom profile for iGodot Desktop Application Edition Editor
# (Windows / macOS / Linux).
#
# Enables DESKTOP_APP_EDITION editor defaults:
# - Default renderer in the release workflow: Mobile (Direct3D 12) on Windows,
#   Compatibility (OpenGL 3) elsewhere
# - New projects automatically include low-processor mode, HiDPI, native
#   subwindows, and Dummy physics engines
# - Built-in `desktop_app` EditorFeatureProfile enabled on first launch
#   (hides 3D workspace & 3D/physics/navigation/tilemap clutter; reversible
#   via Editor > Manage Editor Features)
# - Prunes heavy game-only / 3D / XR modules.
#
# References:
# - https://docs.godotengine.org/zh-cn/4.x/engine_details/development/compiling/optimizing_for_size.html
# - https://docs.godotengine.org/zh-cn/4.x/tutorials/ui/creating_applications.html
#
# Usage:
#   Windows: scons platform=windows target=editor arch=x86_64 d3d12=yes profile=misc/profiles/desktop_app_editor.py
#   Linux:   scons platform=linuxbsd target=editor arch=x86_64 profile=misc/profiles/desktop_app_editor.py
#   macOS:   scons platform=macos target=editor arch=arm64 profile=misc/profiles/desktop_app_editor.py

# ---------------------------------------------------------------------------
# 1. Desktop Application Edition mode & size optimization
# ---------------------------------------------------------------------------
desktop_app_edition = "yes"
optimize = "size"
debug_symbols = "no"
deprecated = "no"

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
# 3. Peripheral & optional component trimming
# (Note: Godot's editor build does not support `disable_3d` / `disable_2d` /
# `disable_physics_*`; 3D/physics UI clutter is hidden via the built-in
# `desktop_app` EditorFeatureProfile instead.)
# ---------------------------------------------------------------------------
sdl = "no"
xaudio2 = "no"
graphite = "no"
accesskit = "no"

# ---------------------------------------------------------------------------
# 4. Disable heavy 3D / XR / game-only modules not needed for desktop GUI apps
# ---------------------------------------------------------------------------
module_astcenc_enabled = "no"
module_basis_universal_enabled = "no"
module_bcdec_enabled = "no"
module_betsy_enabled = "no"
module_camera_enabled = "no"
module_csg_enabled = "no"
module_cvtt_enabled = "no"
module_dds_enabled = "no"
module_enet_enabled = "no"
module_etcpak_enabled = "no"
module_fbx_enabled = "no"
module_gltf_enabled = "no"
module_gridmap_enabled = "no"
module_hdr_enabled = "no"
module_interactive_music_enabled = "no"
module_jolt_physics_enabled = "no"
module_ktx_enabled = "no"
module_lightmapper_rd_enabled = "no"
module_mobile_vr_enabled = "no"
module_multiplayer_enabled = "no"
module_openxr_enabled = "no"
module_raycast_enabled = "no"
module_tga_enabled = "no"
module_theora_enabled = "no"
module_tinyexr_enabled = "no"
module_upnp_enabled = "no"
module_vhacd_enabled = "no"
module_webrtc_enabled = "no"
module_webxr_enabled = "no"
module_xatlas_unwrap_enabled = "no"
