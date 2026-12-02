#include "export.h"

#include "export_plugin.h"

#include "core/object/class_db.h"
#include "editor/export/editor_export.h"
#include "editor/settings/editor_settings.h"

void register_douyin_exporter_types() {
	GDREGISTER_VIRTUAL_CLASS(EditorExportPlatformDouyin);
}

void register_douyin_exporter() {
#ifdef WINDOWS_ENABLED
	EDITOR_DEF("export/douyin/devtools_cli_path", "");
	EditorSettings::get_singleton()->add_property_hint(PropertyInfo(Variant::STRING, "export/douyin/devtools_cli_path", PROPERTY_HINT_GLOBAL_FILE, "*.cmd,*.bat,*.exe"));
#elif defined(MACOS_ENABLED)
	EDITOR_DEF("export/douyin/devtools_cli_path", "");
	EditorSettings::get_singleton()->add_property_hint(PropertyInfo(Variant::STRING, "export/douyin/devtools_cli_path", PROPERTY_HINT_GLOBAL_FILE));
#else
	EDITOR_DEF("export/douyin/devtools_cli_path", "");
	EditorSettings::get_singleton()->add_property_hint(PropertyInfo(Variant::STRING, "export/douyin/devtools_cli_path", PROPERTY_HINT_GLOBAL_FILE));
#endif

	Ref<EditorExportPlatformDouyin> platform;
	platform.instantiate();
	EditorExport::get_singleton()->add_export_platform(platform);
}
