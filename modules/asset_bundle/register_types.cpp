/**************************************************************************/
/*  register_types.cpp                                                    */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             IGODOT ENGINE                              */
/**************************************************************************/

#include "register_types.h"

#include "asset_bundle_builder.h"
#include "asset_bundle_config.h"
#include "asset_manager.h"
#include "asset_manifest.h"

#include "core/config/engine.h"
#include "core/object/class_db.h"

#if defined(WECHAT_ENABLED) || defined(DOUYIN_ENABLED)
#include "platform/wechat/file_access_minigame_pack.h"
#endif

static AssetManager *asset_manager_singleton = nullptr;

void initialize_asset_bundle_module(ModuleInitializationLevel p_level) {
	if (p_level == MODULE_INITIALIZATION_LEVEL_CORE) {
#if defined(WECHAT_ENABLED) || defined(DOUYIN_ENABLED)
		register_minigame_pack_source();
#endif
	}

	if (p_level == MODULE_INITIALIZATION_LEVEL_SCENE) {
		GDREGISTER_CLASS(AssetBundleGroup);
		GDREGISTER_CLASS(AssetBundleConfig);
		GDREGISTER_CLASS(AssetManifest);
		GDREGISTER_CLASS(AssetBundleBuilder);
		GDREGISTER_CLASS(AssetOperation);
		GDREGISTER_CLASS(AssetLoadRequest);
		GDREGISTER_CLASS(AssetManager);

		asset_manager_singleton = memnew(AssetManager);
		Engine::get_singleton()->add_singleton(Engine::Singleton("AssetManager", asset_manager_singleton));
	}
}

void uninitialize_asset_bundle_module(ModuleInitializationLevel p_level) {
	if (p_level == MODULE_INITIALIZATION_LEVEL_SCENE) {
		if (asset_manager_singleton != nullptr) {
			Engine::get_singleton()->remove_singleton("AssetManager");
			memdelete(asset_manager_singleton);
			asset_manager_singleton = nullptr;
		}
	}
}
