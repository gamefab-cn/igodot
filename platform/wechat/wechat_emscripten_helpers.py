import os
import re
import shutil
import subprocess

from SCons.Util import WhereIs

from methods import print_info, print_warning


def run_closure_compiler(target, source, env, for_signature):
    closure_bin = os.path.join(
        os.path.dirname(WhereIs("emcc")),
        "node_modules",
        ".bin",
        "google-closure-compiler",
    )
    cmd = [WhereIs("node"), closure_bin]
    cmd.extend(["--compilation_level", "SIMPLE_OPTIMIZATIONS"])
    for f in source:
        cmd.extend(["--js", f.get_abspath()])
    cmd.extend(["--js_output_file", target[0].get_abspath()])
    return " ".join(cmd)


def create_engine_file(env, target, source):
    if env["use_closure_compiler"]:
        return env.BuildJS(target, source)
    return env.Substfile(target=target, source=[env.File(s) for s in source], SUBST_DICT={})


def _patch_wechat_js_action(target, source, env):
    src_path = str(source[0])
    dst_path = str(target[0])
    with open(src_path, "r", encoding="utf-8") as f:
        code = f.read()

    # Replace browser-only import.meta.url / document.currentScript references.
    code = code.replace("import.meta.url", "''")
    code = re.sub(r"document\.currentScript\b", "null", code)

    # Route WebAssembly API references through WXWebAssembly when present.
    header_shim = (
        "/* Patched by iGodot WeChat Mini Game builder */\n"
        "var WebAssembly = (typeof WXWebAssembly !== 'undefined') ? WXWebAssembly : (typeof WebAssembly !== 'undefined' ? WebAssembly : {});\n"
        "if (typeof WebAssembly.RuntimeError !== 'function') { try { WebAssembly.RuntimeError = Error; } catch (e) {} }\n"
    )
    code = header_shim + code

    # Static compliance check for WeChat Mini Game sandbox (forbids eval / new Function).
    if re.search(r"\bnew\s+Function\s*\(", code):
        print_warning("Detected 'new Function(' in generated Emscripten JS; WeChat Mini Game sandbox forbids dynamic code execution.")
    if re.search(r"(?<![.\w])eval\s*\(", code):
        print_warning("Detected 'eval(' in generated Emscripten JS; WeChat Mini Game sandbox forbids eval().")

    with open(dst_path, "w", encoding="utf-8") as f:
        f.write(code)
    return None


def patch_wechat_js(env, target, source):
    return env.Command(target, source, _patch_wechat_js_action)


def _compress_brotli_action(target, source, env):
    src_path = str(source[0])
    dst_path = str(target[0])

    # Prefer Python brotli module if installed, otherwise fallback to system `brotli` CLI.
    try:
        import brotli  # type: ignore

        with open(src_path, "rb") as fin:
            raw = fin.read()
        compressed = brotli.compress(raw, quality=11)
        with open(dst_path, "wb") as fout:
            fout.write(compressed)
        print_info(f"Compressed {os.path.basename(src_path)} with Python brotli ({len(raw)} -> {len(compressed)} bytes).")
        return None
    except ImportError:
        pass

    brotli_bin = WhereIs("brotli")
    if brotli_bin:
        subprocess.check_call([brotli_bin, "-f", "-q", "11", "-o", dst_path, src_path])
        print_info(f"Compressed {os.path.basename(src_path)} with brotli CLI.")
        return None

    print_warning("Neither Python 'brotli' module nor 'brotli' CLI found. Copying uncompressed wasm as fallback.")
    shutil.copyfile(src_path, dst_path)
    return None


def create_template_zip(env, js, wasm):
    zip_dir = env.Dir(env.GetTemplateZipPath())

    in_files = [
        js,
        wasm,
        "#platform/wechat/js/adapter/weapp-adapter.js",
        "#platform/wechat/js/adapter/performance.js",
        "#platform/wechat/templates/game.js",
        "#platform/wechat/templates/game.json",
        "#platform/wechat/templates/project.config.json",
        "#platform/wechat/templates/subpackage_game.js",
    ]
    out_files = [
        zip_dir.File("godot.js"),
        zip_dir.File("godot.wasm"),
        zip_dir.File("adapter/weapp-adapter.js"),
        zip_dir.File("adapter/performance.js"),
        zip_dir.File("game.js"),
        zip_dir.File("game.json"),
        zip_dir.File("project.config.json"),
        zip_dir.File("subpackage_game.js"),
    ]

    if env["brotli_wasm"]:
        wasm_br = env.Command("#bin/godot.wechat${PROGSUFFIX}.wasm.br", wasm, _compress_brotli_action)
        in_files.append(wasm_br)
        out_files.append(zip_dir.File("godot.wasm.br"))

    zip_files = env.NoCache(env.InstallAs(out_files, in_files))
    env.NoCache(
        env.Zip(
            "#bin/wechat",
            zip_files,
            ZIPROOT=zip_dir,
            ZIPSUFFIX="${PROGSUFFIX}${ZIPSUFFIX}",
        )
    )


def get_template_zip_path(env):
    return "#bin/.wechat_zip"


def add_js_libraries(env, libraries):
    env.Append(JS_LIBS=env.File(libraries))


def add_js_pre(env, js_pre):
    env.Append(JS_PRE=env.File(js_pre))


def add_js_post(env, js_post):
    env.Append(JS_POST=env.File(js_post))


def add_js_externs(env, externs):
    env.Append(JS_EXTERNS=env.File(externs))
