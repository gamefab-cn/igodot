/**************************************************************************/
/*  asset_manager.h                                                       */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             IGODOT ENGINE                              */
/**************************************************************************/

#pragma once

#include "asset_manifest.h"
#include "bundle_downloader.h"

#include "core/io/resource.h"
#include "core/object/object.h"
#include "core/object/ref_counted.h"

class AssetOperation : public RefCounted {
	GDCLASS(AssetOperation, RefCounted);

	bool done = false;
	Error error = OK;
	int64_t downloaded_bytes = 0;
	int64_t total_bytes = 0;

protected:
	static void _bind_methods();

public:
	bool is_done() const { return done; }
	Error get_error() const { return error; }
	int64_t get_downloaded_bytes() const { return downloaded_bytes; }
	int64_t get_total_bytes() const { return total_bytes; }
	float get_progress() const;

	void _notify_progress(int64_t p_downloaded, int64_t p_total);
	void _complete(Error p_err);
};

class AssetLoadRequest : public RefCounted {
	GDCLASS(AssetLoadRequest, RefCounted);

	bool done = false;
	Error error = OK;
	Ref<Resource> resource;

protected:
	static void _bind_methods();

public:
	bool is_done() const { return done; }
	Error get_error() const { return error; }
	Ref<Resource> get_resource() const { return resource; }

	void _complete(const Ref<Resource> &p_res, Error p_err);
};

class AssetManager : public Object {
	GDCLASS(AssetManager, Object);

public:
	enum Mode {
		MODE_EDITOR_DIRECT = 0,
		MODE_OFFLINE = 1,
		MODE_ONLINE = 2,
	};

private:
	struct MountedBundleRecord {
		String bundle_name;
		String base_file;
		String base_mount_path;
		String delta_file;
		String delta_mount_path;
	};

	static AssetManager *singleton;

	Mode mode = MODE_EDITOR_DIRECT;
	bool initialized = false;
	bool prefer_delta_patches = true;
	bool auto_purge_stale_cache = true;
	bool poll_connected = false;

	String local_bundle_dir;
	String manifest_path;
	Vector<uint8_t> decryption_key;

	Ref<AssetManifest> manifest;
	Ref<AssetManifest> previous_manifest;
	BundleDownloader downloader;

	HashMap<String, MountedBundleRecord> mounted_bundles;
	HashMap<String, String> active_delta_base_file; // bundle_name -> previous base file kept on disk for delta patching

	void _ensure_poll_connected();
	void _on_process_frame();
	HashSet<String> _get_protected_cache_files() const;
	String _resolve_local_file_path(const String &p_file) const;
	bool _can_use_delta_for_bundle(const AssetManifest::BundleInfo &p_info, String &r_base_file) const;
	Error _mount_pack_file(const String &p_mount_path, bool p_encrypted);

	Ref<AssetOperation> _download_and_prepare_bundles(const PackedStringArray &p_bundles, bool p_auto_mount);

protected:
	static void _bind_methods();

public:
	static AssetManager *get_singleton() { return singleton; }

	Ref<AssetOperation> initialize(const Dictionary &p_options = Dictionary());
	Ref<AssetOperation> check_update();
	Ref<AssetOperation> download_by_tag(const String &p_tag);
	Ref<AssetOperation> download_bundles(const PackedStringArray &p_bundles);
	Ref<AssetOperation> ensure_asset(const String &p_asset_path);
	Ref<AssetLoadRequest> load_async(const String &p_asset_path, const String &p_type_hint = String());

	Error mount_bundle(const String &p_bundle_name);
	Error unload_bundle(const String &p_bundle_name);
	bool is_bundle_mounted(const String &p_bundle_name) const { return mounted_bundles.has(p_bundle_name); }
	PackedStringArray get_mounted_bundles() const;

	Mode get_mode() const { return mode; }
	bool is_initialized() const { return initialized; }
	Ref<AssetManifest> get_manifest() const { return manifest; }
	void set_decryption_key(const String &p_hex_key);
	void clear_cache();
	void poll();

	AssetManager();
	~AssetManager();
};

VARIANT_ENUM_CAST(AssetManager::Mode);
