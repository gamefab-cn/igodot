import os
import sys
from pathlib import Path
from typing import TYPE_CHECKING

from wechat_emscripten_helpers import (
    add_js_externs,
    add_js_libraries,
    add_js_post,
    add_js_pre,
    create_engine_file,
    create_template_zip,
    get_template_zip_path,
    patch_wechat_js,
    run_closure_compiler,
)
from SCons.Util import WhereIs

from methods import get_compiler_version, print_error, print_info, print_warning
from platform_methods import validate_arch

if TYPE_CHECKING:
    from SCons.Script.SConscript import SConsEnvironment


def get_name():
    return "WeChat Mini Game"


def can_build():
    return WhereIs("emcc") is not None


def get_tools(env: "SConsEnvironment"):
    return ["cc", "c++", "ar", "link", "textfile", "zip"]


def get_opts():
    from SCons.Variables import BoolVariable, EnumVariable

    return [
        ("initial_memory", "Initial WASM memory (in MiB)", 32),
        ("maximum_memory", "Maximum WASM memory (in MiB, helps avoid iOS OOM)", 512),
        ("stack_size", "WASM stack size (in KiB)", 5120),
        EnumVariable(
            "use_assertions", "Use Emscripten runtime assertions", "auto", ["auto", "no", "yes", "extra"], ignorecase=2
        ),
        BoolVariable("use_closure_compiler", "Use closure compiler to minimize JavaScript code", False),
        BoolVariable("wasm_simd", "Use WebAssembly SIMD (may reduce compatibility on older WeChat clients)", False),
        BoolVariable(
            "wasm_eh",
            "Use WebAssembly Exception Handling for longjmp (disable for broader iOS WXWebAssembly compatibility)",
            False,
        ),
        BoolVariable("brotli_wasm", "Pre-compress godot.wasm into godot.wasm.br in export template", True),
    ]


def get_doc_classes():
    return [
        "EditorExportPlatformWeChat",
    ]


def get_doc_path():
    return "doc_classes"


def get_flags():
    return {
        "arch": "wasm32",
        "target": "template_debug",
        "threads": False,
        "builtin_pcre2_with_jit": False,
        "vulkan": False,
        "module_raycast_enabled": False,
        "module_webxr_enabled": False,
        "module_webrtc_enabled": False,
        "module_upnp_enabled": False,
        "module_openxr_enabled": False,
        "optimize": "size",
    }


def library_emitter(target, source, env):
    env.Depends(source, env.Value(get_compiler_version(env)))
    return target, source


def configure(env: "SConsEnvironment"):
    if env.editor_build:
        print_error("WeChat Mini Game platform does not support editor builds. Use target=template_debug or template_release.")
        sys.exit(255)

    env["CC"] = "emcc"
    env["CXX"] = "em++"
    env["AR"] = "emar"
    env["RANLIB"] = "emranlib"

    cc_version = get_compiler_version(env)
    cc_semver = (cc_version["major"], cc_version["minor"], cc_version["patch"])
    if cc_semver < (4, 0, 0):
        print_error("The minimum Emscripten version to build Godot is 4.0.0, detected: {}.{}.{}".format(*cc_semver))
        sys.exit(255)

    env.Append(LIBEMITTER=[library_emitter])

    env["EXPORTED_FUNCTIONS"] = ["_main"]
    env["EXPORTED_RUNTIME_METHODS"] = []

    supported_arches = ["wasm32"]
    validate_arch(env["arch"], get_name(), supported_arches)

    # WeChat Mini Game strictly forbids SharedArrayBuffer / pthreads and dynamic eval.
    if env["threads"]:
        print_warning('WeChat Mini Game does not support SharedArrayBuffer threads. Forcing "threads=no".')
        env["threads"] = False

    try:
        env["initial_memory"] = int(env["initial_memory"])
        env["maximum_memory"] = int(env["maximum_memory"])
    except Exception:
        print_error("initial_memory and maximum_memory must be valid integers")
        sys.exit(255)

    if env["maximum_memory"] < env["initial_memory"]:
        print_warning("maximum_memory < initial_memory, clamping maximum_memory to initial_memory.")
        env["maximum_memory"] = env["initial_memory"]

    emcc_path = Path(str(WhereIs("emcc")))
    while emcc_path.is_symlink():
        emcc_path = emcc_path.readlink()  # type: ignore[attr-defined]
    emscripten_include_path = emcc_path.parent.joinpath("cache", "sysroot", "include")
    env.Append(CPPPATH=[emscripten_include_path])

    # Assertions
    if env["use_assertions"] == "auto":
        env["use_assertions"] = "yes" if env.debug_features else "no"
    if env["use_assertions"] == "yes":
        print_info("Building with runtime assertions.")
        env.Append(LINKFLAGS=["-sASSERTIONS=1"])
    elif env["use_assertions"] == "extra":
        print_info("Building with runtime assertions with extra tests.")
        env.Append(LINKFLAGS=["-sASSERTIONS=2"])

    if env["debug_symbols"]:
        env.Append(LINKFLAGS=["--profiling-funcs"])

    env.Append(LINKFLAGS=[f"-sINITIAL_MEMORY={env['initial_memory']}MB"])
    env.Append(LINKFLAGS=[f"-sMAXIMUM_MEMORY={env['maximum_memory']}MB"])
    env.Append(LINKFLAGS=["-sALLOW_MEMORY_GROWTH=1"])

    env["ENV"] = os.environ

    # LTO
    if env["lto"] == "auto":
        env["lto"] = "thin"
    if env["lto"] != "none":
        if env["lto"] == "thin":
            env.Append(CCFLAGS=["-flto=thin"])
            env.Append(LINKFLAGS=["-flto=thin"])
        else:
            env.Append(CCFLAGS=["-flto"])
            env.Append(LINKFLAGS=["-flto"])

    # Closure compiler
    if env["use_closure_compiler"]:
        env.Append(LINKFLAGS=["--closure", "1"])
        jscc = env.Builder(generator=run_closure_compiler, suffix=".cc.js", src_suffix=".js")
        env.Append(BUILDERS={"BuildJS": jscc})

    # Helper methods
    env["JS_LIBS"] = []
    env["JS_PRE"] = []
    env["JS_POST"] = []
    env["JS_EXTERNS"] = []
    env.AddMethod(add_js_libraries, "AddJSLibraries")
    env.AddMethod(add_js_pre, "AddJSPre")
    env.AddMethod(add_js_post, "AddJSPost")
    env.AddMethod(add_js_externs, "AddJSExterns")
    env.AddMethod(create_engine_file, "CreateEngineFile")
    env.AddMethod(patch_wechat_js, "PatchWeChatJS")
    env.AddMethod(get_template_zip_path, "GetTemplateZipPath")
    env.AddMethod(create_template_zip, "CreateTemplateZip")

    env["ARCOM_POSIX"] = env["ARCOM"].replace("$TARGET", "$TARGET.posix").replace("$SOURCES", "$SOURCES.posix")
    env["ARCOM"] = "${TEMPFILE('$ARCOM_POSIX','$ARCOMSTR')}"

    env["OBJPREFIX"] = ""
    env["OBJSUFFIX"] = ".o"
    env["PROGPREFIX"] = ""
    env["PROGSUFFIX"] = ""
    env["LIBPREFIX"] = "lib"
    env["LIBSUFFIX"] = ".a"
    env["LIBPREFIXES"] = ["$LIBPREFIX"]
    env["LIBSUFFIXES"] = ["$LIBSUFFIX"]

    # Reuse platform/web headers while allowing WECHAT_ENABLED overrides.
    env.Prepend(CPPPATH=["#platform/wechat", "#platform/web"])
    env.Append(CPPDEFINES=["WEB_ENABLED", "WECHAT_ENABLED", "UNIX_ENABLED", "UNIX_SOCKET_UNAVAILABLE"])

    if env["opengl3"]:
        env.AppendUnique(CPPDEFINES=["GLES3_ENABLED"])
        env.Append(LINKFLAGS=["-sMAX_WEBGL_VERSION=2"])
        env.Append(LINKFLAGS=["-sOFFSCREEN_FRAMEBUFFER=1"])
        env.Append(LINKFLAGS=["-sGL_ENABLE_GET_PROC_ADDRESS=0"])

    env.Append(LINKFLAGS=[f"-sSTACK_SIZE={env['stack_size']}KB"])

    if env["wasm_simd"]:
        env.Append(CCFLAGS=["-msimd128"])

    # Only generate web environment glue (no node/shell/worker).
    env.Append(LINKFLAGS=["-sENVIRONMENT=web"])

    # Exception / longjmp compatibility for WXWebAssembly.
    if env["wasm_eh"]:
        env.Append(CCFLAGS=["-sSUPPORT_LONGJMP='wasm'"])
        env.Append(LINKFLAGS=["-sSUPPORT_LONGJMP='wasm'"])
    else:
        env.Append(CCFLAGS=["-sSUPPORT_LONGJMP='emscripten'"])
        env.Append(LINKFLAGS=["-sSUPPORT_LONGJMP='emscripten'"])

    # Avoid dynamic code execution in WeChat Mini Game sandbox.
    env.Append(LINKFLAGS=["-sDYNAMIC_EXECUTION=0"])
    env.Append(LINKFLAGS=["-sINVOKE_RUN=0"])

    heap_arrays = [f"HEAP{heap_type}{heap_size}" for heap_size in [8, 16, 32, 64] for heap_type in ["", "U"]] + [
        "HEAPF32",
        "HEAPF64",
    ]
    env["EXPORTED_RUNTIME_METHODS"] += ["callMain", "cwrap"] + heap_arrays
    env["EXPORTED_FUNCTIONS"] += ["_malloc", "_free"]

    env.Append(LINKFLAGS=["-sEXIT_RUNTIME=1"])
    env.Append(LINKFLAGS=["-sGL_WORKAROUND_SAFARI_GETCONTEXT_BUG=0"])
    env.Append(CPPDEFINES=["GDSCRIPT_NO_LSP"])
