#include "export_plugin.h"

#include "logo_svg.gen.h"
#include "run_icon_svg.gen.h"

#include "core/config/project_settings.h"
#include "core/io/dir_access.h"
#include "core/io/file_access.h"
#include "core/io/zip_io.h"
#include "core/os/os.h"
#include "editor/export/editor_export.h"
#include "editor/file_system/editor_paths.h"
#include "editor/import/resource_importer_texture_settings.h"
#include "editor/settings/editor_settings.h"
#include "editor/themes/editor_scale.h"
#include "scene/resources/image_texture.h"

#include "modules/modules_enabled.gen.h" // IWYU pragma: keep. For mono.
#include "modules/svg/image_loader_svg.h"

Error EditorExportPlatformDouyin::_write_or_error(const uint8_t *p_content, int p_size, const String &p_path) {
	Ref<DirAccess> da = DirAccess::create(DirAccess::ACCESS_FILESYSTEM);
	const String parent = p_path.get_base_dir();
	if (!parent.is_empty() && !da->dir_exists(parent)) {
		da->make_dir_recursive(parent);
	}
	Ref<FileAccess> f = FileAccess::open(p_path, FileAccess::WRITE);
	if (f.is_null()) {
		add_message(EXPORT_MESSAGE_ERROR, TTR("Export"), vformat(TTR("Could not write file: \"%s\"."), p_path));
		return ERR_FILE_CANT_WRITE;
	}
	f->store_buffer(p_content, p_size);
	return OK;
}

void EditorExportPlatformDouyin::_replace_strings(const HashMap<String, String> &p_replaces, Vector<uint8_t> &r_template) {
	String str_template = String::utf8(reinterpret_cast<const char *>(r_template.ptr()), r_template.size());
	for (const KeyValue<String, String> &E : p_replaces) {
		str_template = str_template.replace(E.key, E.value);
	}
	CharString cs = str_template.utf8();
	r_template.resize(cs.length());
	for (int i = 0; i < cs.length(); i++) {
		r_template.write[i] = cs[i];
	}
}

Error EditorExportPlatformDouyin::_patch_text_file(const String &p_path, const HashMap<String, String> &p_replaces) {
	Ref<FileAccess> f = FileAccess::open(p_path, FileAccess::READ);
	if (f.is_null()) {
		add_message(EXPORT_MESSAGE_ERROR, TTR("Export"), vformat(TTR("Could not read file: \"%s\"."), p_path));
		return ERR_FILE_CANT_READ;
	}
	Vector<uint8_t> buf;
	buf.resize(f->get_length());
	f->get_buffer(buf.ptrw(), buf.size());
	f.unref();

	_replace_strings(p_replaces, buf);
	return _write_or_error(buf.ptr(), buf.size(), p_path);
}

Error EditorExportPlatformDouyin::_extract_template(const String &p_template, const String &p_dir, bool p_wasm_in_subpackage, bool p_use_brotli) {
	Ref<FileAccess> io_fa;
	zlib_filefunc_def io = zipio_create_io(&io_fa);
	unzFile pkg = unzOpen2(p_template.utf8().get_data(), &io);

	if (!pkg) {
		add_message(EXPORT_MESSAGE_ERROR, TTR("Prepare Templates"), vformat(TTR("Could not open template for export: \"%s\"."), p_template));
		return ERR_FILE_NOT_FOUND;
	}

	if (unzGoToFirstFile(pkg) != UNZ_OK) {
		add_message(EXPORT_MESSAGE_ERROR, TTR("Prepare Templates"), vformat(TTR("Invalid export template: \"%s\"."), p_template));
		unzClose(pkg);
		return ERR_FILE_CORRUPT;
	}

	const String wasm_target_file = p_use_brotli ? "godot.wasm.br" : "godot.wasm";
	const String wasm_skip_file = p_use_brotli ? "godot.wasm" : "godot.wasm.br";

	do {
		unz_file_info info;
		char fname[16384];
		unzGetCurrentFileInfo(pkg, &info, fname, 16384, nullptr, 0, nullptr, 0);

		String file = String::utf8(fname);
		if (file.ends_with("/")) {
			continue;
		}
		if (file == wasm_skip_file) {
			continue;
		}

		Vector<uint8_t> data;
		data.resize(info.uncompressed_size);
		unzOpenCurrentFile(pkg);
		unzReadCurrentFile(pkg, data.ptrw(), data.size());
		unzCloseCurrentFile(pkg);

		String dst;
		if (file == wasm_target_file) {
			dst = p_wasm_in_subpackage ? p_dir.path_join("subpackages/wasm").path_join(file) : p_dir.path_join(file);
		} else if (file == "subpackage_game.js") {
			if (!p_wasm_in_subpackage) {
				continue;
			}
			dst = p_dir.path_join("subpackages/wasm/game.js");
		} else {
			dst = p_dir.path_join(file);
		}

		Error err = _write_or_error(data.ptr(), data.size(), dst);
		if (err != OK) {
			unzClose(pkg);
			return err;
		}
	} while (unzGoToNextFile(pkg) == UNZ_OK);

	unzClose(pkg);
	return OK;
}

void EditorExportPlatformDouyin::get_preset_features(const Ref<EditorExportPreset> &p_preset, List<String> *r_features) const {
	if (p_preset->get("vram_texture_compression/for_mobile")) {
		r_features->push_back("etc2");
		r_features->push_back("astc");
	}
	r_features->push_back("nothreads");
	r_features->push_back("douyin");
}

void EditorExportPlatformDouyin::get_export_options(List<ExportOption> *r_options) const {
	r_options->push_back(ExportOption(PropertyInfo(Variant::STRING, "custom_template/debug", PROPERTY_HINT_GLOBAL_FILE, "*.zip"), ""));
	r_options->push_back(ExportOption(PropertyInfo(Variant::STRING, "custom_template/release", PROPERTY_HINT_GLOBAL_FILE, "*.zip"), ""));

	r_options->push_back(ExportOption(PropertyInfo(Variant::STRING, "douyin/app_id"), "testappid"));
	r_options->push_back(ExportOption(PropertyInfo(Variant::STRING, "douyin/project_name"), ""));
	r_options->push_back(ExportOption(PropertyInfo(Variant::STRING, "douyin/device_orientation", PROPERTY_HINT_ENUM, "portrait,landscape"), "portrait"));
	r_options->push_back(ExportOption(PropertyInfo(Variant::BOOL, "douyin/show_status_bar"), false));
	r_options->push_back(ExportOption(PropertyInfo(Variant::BOOL, "douyin/enable_ios_high_performance_mode"), false));
	r_options->push_back(ExportOption(PropertyInfo(Variant::INT, "douyin/network_timeout_ms", PROPERTY_HINT_RANGE, "5000,120000,1000"), 30000));

	r_options->push_back(ExportOption(PropertyInfo(Variant::BOOL, "douyin/wasm_in_subpackage"), true));
	r_options->push_back(ExportOption(PropertyInfo(Variant::BOOL, "douyin/use_brotli_wasm"), true));
	r_options->push_back(ExportOption(PropertyInfo(Variant::STRING, "douyin/pck_load_mode", PROPERTY_HINT_ENUM, "local_subpackage,remote_cdn"), "local_subpackage", true));
	r_options->push_back(ExportOption(PropertyInfo(Variant::STRING, "douyin/cdn_base_url"), ""));

	r_options->push_back(ExportOption(PropertyInfo(Variant::BOOL, "vram_texture_compression/for_mobile"), true));
}

bool EditorExportPlatformDouyin::get_export_option_visibility(const EditorExportPreset *p_preset, const String &p_option) const {
	if (p_option == "custom_template/debug" || p_option == "custom_template/release") {
		return p_preset->are_advanced_options_enabled();
	}
	if (p_option == "douyin/cdn_base_url") {
		return String(p_preset->get("douyin/pck_load_mode")) == "remote_cdn";
	}
	return true;
}

String EditorExportPlatformDouyin::get_name() const {
	return "Douyin Mini Game";
}

String EditorExportPlatformDouyin::get_os_name() const {
	return "Douyin";
}

Ref<Texture2D> EditorExportPlatformDouyin::get_logo() const {
	return logo;
}

bool EditorExportPlatformDouyin::has_valid_export_configuration(const Ref<EditorExportPreset> &p_preset, String &r_error, bool &r_missing_templates, bool p_debug) const {
#ifdef MODULE_MONO_ENABLED
	r_error += TTR("Exporting to Douyin Mini Game is not supported when using C#/.NET.") + "\n";
	return false;
#else
	String err;
	bool dvalid = exists_export_template(_get_template_name(true), &err);
	bool rvalid = exists_export_template(_get_template_name(false), &err);

	if (p_preset->get("custom_template/debug") != "") {
		dvalid = FileAccess::exists(p_preset->get("custom_template/debug"));
		if (!dvalid) {
			err += TTR("Custom debug template not found.") + "\n";
		}
	}
	if (p_preset->get("custom_template/release") != "") {
		rvalid = FileAccess::exists(p_preset->get("custom_template/release"));
		if (!rvalid) {
			err += TTR("Custom release template not found.") + "\n";
		}
	}

	bool valid = dvalid || rvalid;
	r_missing_templates = !valid;

	if (String(p_preset->get("douyin/pck_load_mode")) == "remote_cdn") {
		String cdn_url = String(p_preset->get("douyin/cdn_base_url")).strip_edges();
		if (cdn_url.is_empty() || (!cdn_url.begins_with("https://") && !cdn_url.begins_with("http://"))) {
			err += TTR("Remote CDN mode requires a valid HTTP/HTTPS URL in 'douyin/cdn_base_url'.") + "\n";
			valid = false;
		}
	}

	if (!err.is_empty()) {
		r_error = err;
	}
	return valid;
#endif
}

bool EditorExportPlatformDouyin::has_valid_project_configuration(const Ref<EditorExportPreset> &p_preset, String &r_error) const {
	String err;
	bool valid = true;

	if (p_preset->get("vram_texture_compression/for_mobile")) {
		if (!ResourceImporterTextureSettings::should_import_etc2_astc()) {
			if (EditorNode::is_cmdline_mode()) {
				err += TTR("ETC2/ASTC texture compression is required for Douyin Mini Game export. Enable 'Import ETC2 ASTC' in Project Settings > Rendering > Textures > VRAM Compression.") + "\n";
			}
			valid = false;
		}
	}

	if (!err.is_empty()) {
		r_error = err;
	}
	return valid;
}

List<String> EditorExportPlatformDouyin::get_binary_extensions(const Ref<EditorExportPreset> &p_preset) const {
	List<String> list;
	list.push_back("json");
	return list;
}

Error EditorExportPlatformDouyin::export_project(const Ref<EditorExportPreset> &p_preset, bool p_debug, const String &p_path, BitField<EditorExportPlatform::DebugFlags> p_flags, bool p_notify) {
	ExportNotifier notifier(*this, p_preset, p_debug, p_path, p_flags, p_notify);

	const String base_dir = p_path.get_base_dir();
	if (!DirAccess::exists(base_dir)) {
		add_message(EXPORT_MESSAGE_ERROR, TTR("Export"), vformat(TTR("Target folder does not exist or is inaccessible: \"%s\""), base_dir));
		return ERR_FILE_BAD_PATH;
	}

	String template_path = p_debug ? String(p_preset->get("custom_template/debug")) : String(p_preset->get("custom_template/release"));
	template_path = template_path.strip_edges();
	if (template_path.is_empty()) {
		template_path = find_export_template(_get_template_name(p_debug));
	}
	if (template_path.is_empty() || !FileAccess::exists(template_path)) {
		add_message(EXPORT_MESSAGE_ERROR, TTR("Prepare Templates"), vformat(TTR("Template file not found: \"%s\"."), template_path));
		return ERR_FILE_NOT_FOUND;
	}

	const bool wasm_in_subpackage = p_preset->get("douyin/wasm_in_subpackage");
	const bool use_brotli = p_preset->get("douyin/use_brotli_wasm");
	const String pck_mode = p_preset->get("douyin/pck_load_mode");
	const bool is_cdn_mode = (pck_mode == "remote_cdn");

	Error err = _extract_template(template_path, base_dir, wasm_in_subpackage, use_brotli);
	if (err != OK) {
		return err;
	}

	// Export pack to either cdn/ (remote mode) or subpackages/data/ (local_subpackage mode).
	// Douyin Mini Game package upload whitelist allows `.bin` but disallows `.pck`,
	// so local packages store the pack as `.pck.bin` inside a subpackage (keeping main package <= 4 MiB)
	// while mounting it as `game.pck` inside Emscripten MEMFS.
	String pck_rel_dir = is_cdn_mode ? "cdn" : "subpackages/data";
	Ref<DirAccess> da = DirAccess::create(DirAccess::ACCESS_FILESYSTEM);
	da->make_dir_recursive(base_dir.path_join(pck_rel_dir));

	String pck_file_name = is_cdn_mode ? "game.pck" : "game.pck.bin";
	String pck_dest = base_dir.path_join(pck_rel_dir).path_join(pck_file_name);
	Vector<SharedObject> shared_objects;
	err = save_pack(p_preset, p_debug, pck_dest, &shared_objects);
	if (err != OK) {
		add_message(EXPORT_MESSAGE_ERROR, TTR("Export"), vformat(TTR("Could not write file: \"%s\"."), pck_dest));
		return err;
	}

	// Rename CDN pck with MD5 hash for cache busting; create required subpackage entry game.js for local mode.
	String pck_url;
	String pck_subpackage;
	if (is_cdn_mode) {
		String md5 = FileAccess::get_md5(pck_dest).substr(0, 12);
		String hashed_name = vformat("game.%s.pck", md5);
		String hashed_dest = base_dir.path_join(pck_rel_dir).path_join(hashed_name);
		da->rename(pck_dest, hashed_dest);
		String cdn_base = String(p_preset->get("douyin/cdn_base_url")).strip_edges();
		if (!cdn_base.ends_with("/")) {
			cdn_base += "/";
		}
		pck_url = cdn_base + hashed_name;
	} else {
		const char *data_sp_js = "// Required entry file for Douyin Mini Game data subpackage.\n";
		err = _write_or_error(reinterpret_cast<const uint8_t *>(data_sp_js), strlen(data_sp_js), base_dir.path_join("subpackages/data/game.js"));
		if (err != OK) {
			return err;
		}
		pck_url = "subpackages/data/game.pck.bin";
		pck_subpackage = "data";
	}

	// Build subPackages array for game.json (Douyin Mini Game requires camelCase `subPackages`).
	Array subpackages;
	if (wasm_in_subpackage) {
		Dictionary sp;
		sp["name"] = "wasm";
		sp["root"] = "subpackages/wasm/";
		subpackages.push_back(sp);
	}
	if (!pck_subpackage.is_empty()) {
		Dictionary sp;
		sp["name"] = pck_subpackage;
		sp["root"] = "subpackages/data/";
		subpackages.push_back(sp);
	}

	// Patch game.json.
	HashMap<String, String> game_json_replaces;
	game_json_replaces["$GODOT_DOUYIN_ORIENTATION"] = String(p_preset->get("douyin/device_orientation"));
	game_json_replaces["$GODOT_DOUYIN_SHOW_STATUS_BAR"] = bool(p_preset->get("douyin/show_status_bar")) ? "true" : "false";
	game_json_replaces["$GODOT_DOUYIN_IOS_HIGH_PERF"] = bool(p_preset->get("douyin/enable_ios_high_performance_mode")) ? "true" : "false";
	game_json_replaces["$GODOT_DOUYIN_NETWORK_TIMEOUT"] = String::num_int64(int(p_preset->get("douyin/network_timeout_ms")));
	game_json_replaces["$GODOT_DOUYIN_SUBPACKAGES"] = Variant(subpackages).to_json_string();
	err = _patch_text_file(base_dir.path_join("game.json"), game_json_replaces);
	if (err != OK) {
		return err;
	}

	// Patch project.config.json.
	String proj_name = String(p_preset->get("douyin/project_name")).strip_edges();
	if (proj_name.is_empty()) {
		proj_name = String(get_project_setting(p_preset, "application/config/name")).strip_edges();
		if (proj_name.is_empty()) {
			proj_name = "iGodotDouyinGame";
		}
	}
	HashMap<String, String> proj_cfg_replaces;
	proj_cfg_replaces["$GODOT_DOUYIN_APPID"] = String(p_preset->get("douyin/app_id")).strip_edges();
	proj_cfg_replaces["$GODOT_DOUYIN_PROJECT_NAME"] = proj_name;
	err = _patch_text_file(base_dir.path_join("project.config.json"), proj_cfg_replaces);
	if (err != OK) {
		return err;
	}

	// Patch game.js config.
	const String wasm_filename = use_brotli ? "godot.wasm.br" : "godot.wasm";
	const String wasm_path = wasm_in_subpackage ? ("subpackages/wasm/" + wasm_filename) : wasm_filename;
	Vector<String> flags = gen_export_flags(p_flags & (~DEBUG_FLAG_DUMB_CLIENT));
	Array args;
	for (int i = 0; i < flags.size(); i++) {
		args.push_back(flags[i]);
	}

	Dictionary tt_config;
	tt_config["executable"] = "godot";
	tt_config["wasmPath"] = wasm_path;
	tt_config["wasmSubpackage"] = wasm_in_subpackage ? "wasm" : "";
	tt_config["mainPack"] = "game.pck";
	tt_config["pckUrl"] = pck_url;
	tt_config["pckSubpackage"] = pck_subpackage;
	tt_config["args"] = args;

	HashMap<String, String> game_js_replaces;
	game_js_replaces["$GODOT_DOUYIN_CONFIG"] = Variant(tt_config).to_json_string();
	err = _patch_text_file(base_dir.path_join("game.js"), game_js_replaces);
	if (err != OK) {
		return err;
	}

	return OK;
}

bool EditorExportPlatformDouyin::poll_export() {
	const String cli_path = String(EDITOR_GET("export/douyin/devtools_cli_path")).strip_edges();
	bool prev = devtools_available;
	devtools_available = false;

	Ref<EditorExportPreset> preset = EditorExport::get_singleton()->get_runnable_preset_for_platform(this);
	if (preset.is_valid() && !cli_path.is_empty() && FileAccess::exists(cli_path)) {
		String err;
		bool missing = false;
		if (has_valid_export_configuration(preset, err, missing, true) && has_valid_project_configuration(preset, err)) {
			devtools_available = true;
		}
	}
	return devtools_available != prev;
}

int EditorExportPlatformDouyin::get_options_count() const {
	return devtools_available ? 1 : 0;
}

String EditorExportPlatformDouyin::get_option_label(int p_index) const {
	return p_index == 0 ? TTR("Open in Douyin DevTools") : String();
}

String EditorExportPlatformDouyin::get_option_tooltip(int p_index) const {
	return p_index == 0 ? TTR("Export project and open in Douyin Mini Game DevTools (via tmg CLI).") : String();
}

Error EditorExportPlatformDouyin::run(const Ref<EditorExportPreset> &p_preset, int p_option, BitField<EditorExportPlatform::DebugFlags> p_debug_flags) {
	if (p_option != 0) {
		return ERR_INVALID_PARAMETER;
	}
	const String cli_path = String(EDITOR_GET("export/douyin/devtools_cli_path")).strip_edges();
	if (cli_path.is_empty() || !FileAccess::exists(cli_path)) {
		add_message(EXPORT_MESSAGE_ERROR, TTR("Run"), TTR("Douyin DevTools CLI (tmg) path is not configured in Editor Settings > Export > Douyin."));
		return ERR_FILE_NOT_FOUND;
	}

	const String cache_dir = EditorPaths::get_singleton()->get_temp_dir().path_join("douyin");
	Ref<DirAccess> da = DirAccess::create(DirAccess::ACCESS_FILESYSTEM);
	da->make_dir_recursive(cache_dir);

	Error err = export_project(p_preset, true, cache_dir.path_join("game.json"), p_debug_flags);
	if (err != OK) {
		return err;
	}

	// Official Douyin Mini Game IDE CLI (tt-minigame-ide-cli): `tmg open <project-path>`
	List<String> args;
	args.push_back("open");
	args.push_back(cache_dir);
	return OS::get_singleton()->create_process(cli_path, args);
}

Ref<Texture2D> EditorExportPlatformDouyin::get_run_icon() const {
	return run_icon;
}

void EditorExportPlatformDouyin::initialize() {
	if (EditorNode::get_singleton()) {
		Ref<Image> img = memnew(Image);
		const bool upsample = !Math::is_equal_approx(Math::round(EDSCALE), EDSCALE);

		ImageLoaderSVG::create_image_from_string(img, _douyin_logo_svg, EDSCALE, upsample, HashMap<Color, Color>());
		logo = ImageTexture::create_from_image(img);

		ImageLoaderSVG::create_image_from_string(img, _douyin_run_icon_svg, EDSCALE, upsample, HashMap<Color, Color>());
		run_icon = ImageTexture::create_from_image(img);
	}
}
