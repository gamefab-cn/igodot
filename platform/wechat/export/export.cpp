#include "export.h"

#include "export_plugin.h"

#include "core/object/class_db.h"
#include "editor/export/editor_export.h"
#include "editor/settings/editor_settings.h"

void register_wechat_exporter_types() {
	GDREGISTER_VIRTUAL_CLASS(EditorExportPlatformWeChat);
}

void register_wechat_exporter() {
#ifdef WINDOWS_ENABLED
	EDITOR_DEF("export/wechat/devtools_cli_path", "");
	EditorSettings::get_singleton()->add_property_hint(PropertyInfo(Variant::STRING, "export/wechat/devtools_cli_path", PROPERTY_HINT_GLOBAL_FILE, "*.bat,*.exe"));
#elif defined(MACOS_ENABLED)
	EDITOR_DEF("export/wechat/devtools_cli_path", "/Applications/wechatwebdevtools.app/Contents/MacOS/cli");
	EditorSettings::get_singleton()->add_property_hint(PropertyInfo(Variant::STRING, "export/wechat/devtools_cli_path", PROPERTY_HINT_GLOBAL_FILE));
#else
	EDITOR_DEF("export/wechat/devtools_cli_path", "");
	EditorSettings::get_singleton()->add_property_hint(PropertyInfo(Variant::STRING, "export/wechat/devtools_cli_path", PROPERTY_HINT_GLOBAL_FILE));
#endif

	Ref<EditorExportPlatformWeChat> platform;
	platform.instantiate();
	EditorExport::get_singleton()->add_export_platform(platform);
}
