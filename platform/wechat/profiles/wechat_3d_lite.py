# SCons custom profile for lightweight 3D WeChat Mini Game export templates.
# Usage: scons platform=wechat target=template_release profile=platform/wechat/profiles/wechat_3d_lite.py

optimize = "size"
lto = "full"
debug_symbols = "no"
use_assertions = "no"
threads = "no"
wasm_simd = "no"
wasm_eh = "no"
brotli_wasm = "yes"

disable_3d = "no"
deprecated = "no"

# Disable desktop/VR/heavy optional modules while retaining 3D + GodotPhysics3D.
module_camera_enabled = "no"
module_csg_enabled = "no"
module_enet_enabled = "no"
module_gridmap_enabled = "no"
module_jolt_physics_enabled = "no"
module_mobile_vr_enabled = "no"
module_navigation_3d_enabled = "no"
module_openxr_enabled = "no"
module_raycast_enabled = "no"
module_theora_enabled = "no"
module_upnp_enabled = "no"
module_vhacd_enabled = "no"
module_webrtc_enabled = "no"
module_webxr_enabled = "no"
