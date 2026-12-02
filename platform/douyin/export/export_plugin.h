#pragma once

#include "editor/editor_node.h"
#include "editor/export/editor_export_platform.h"

class ImageTexture;

class EditorExportPlatformDouyin : public EditorExportPlatform {
	GDCLASS(EditorExportPlatformDouyin, EditorExportPlatform);

	Ref<ImageTexture> logo;
	Ref<ImageTexture> run_icon;
	bool devtools_available = false;

	String _get_template_name(bool p_debug) const {
		return p_debug ? "douyin_debug.zip" : "douyin_release.zip";
	}

	Error _extract_template(const String &p_template, const String &p_dir, bool p_wasm_in_subpackage, bool p_use_brotli);
	void _replace_strings(const HashMap<String, String> &p_replaces, Vector<uint8_t> &r_template);
	Error _patch_text_file(const String &p_path, const HashMap<String, String> &p_replaces);
	Error _write_or_error(const uint8_t *p_content, int p_len, const String &p_path);

public:
	virtual void get_preset_features(const Ref<EditorExportPreset> &p_preset, List<String> *r_features) const override;

	virtual void get_export_options(List<ExportOption> *r_options) const override;
	virtual bool get_export_option_visibility(const EditorExportPreset *p_preset, const String &p_option) const override;

	virtual String get_name() const override;
	virtual String get_os_name() const override;
	virtual Ref<Texture2D> get_logo() const override;

	virtual bool has_valid_export_configuration(const Ref<EditorExportPreset> &p_preset, String &r_error, bool &r_missing_templates, bool p_debug = false) const override;
	virtual bool has_valid_project_configuration(const Ref<EditorExportPreset> &p_preset, String &r_error) const override;
	virtual List<String> get_binary_extensions(const Ref<EditorExportPreset> &p_preset) const override;
	virtual Error export_project(const Ref<EditorExportPreset> &p_preset, bool p_debug, const String &p_path, BitField<EditorExportPlatform::DebugFlags> p_flags = 0, bool p_notify = true) override;

	virtual bool poll_export() override;
	virtual int get_options_count() const override;
	virtual String get_option_label(int p_index) const override;
	virtual String get_option_tooltip(int p_index) const override;
	virtual Error run(const Ref<EditorExportPreset> &p_preset, int p_option, BitField<EditorExportPlatform::DebugFlags> p_debug_flags) override;
	virtual Ref<Texture2D> get_run_icon() const override;

	virtual void get_platform_features(List<String> *r_features) const override {
		r_features->push_back("douyin");
		r_features->push_back("douyin_minigame");
		r_features->push_back("web");
		r_features->push_back("mobile");
	}

	virtual void resolve_platform_feature_priorities(const Ref<EditorExportPreset> &p_preset, HashSet<String> &p_features) override {}

	virtual void initialize() override;
	~EditorExportPlatformDouyin() = default;
};
