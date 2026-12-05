/**************************************************************************/
/*  asset_manager.cpp                                                     */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             IGODOT ENGINE                              */
/**************************************************************************/

#include "asset_manager.h"

#include "core/config/engine.h"
#include "core/config/project_settings.h"
#include "core/io/file_access.h"
#include "core/io/file_access_pack.h"
#include "core/io/json.h"
#include "core/io/resource_loader.h"
#include "core/object/callable_mp.h"
#include "core/object/class_db.h"
#include "core/os/os.h"
#include "scene/main/scene_tree.h"

#include <memory>

AssetManager *AssetManager::singleton = nullptr;

float AssetOperation::get_progress() const {
	if (done && error == OK) {
		return 1.0f;
	}
	if (total_bytes <= 0) {
		return 0.0f;
	}
	return CLAMP((float)downloaded_bytes / (float)total_bytes, 0.0f, 1.0f);
}

void AssetOperation::_notify_progress(int64_t p_downloaded, int64_t p_total) {
	downloaded_bytes = p_downloaded;
	total_bytes = p_total;
	emit_signal("progress_changed", downloaded_bytes, total_bytes);
}

void AssetOperation::_complete(Error p_err) {
	if (done) {
		return;
	}
	done = true;
	error = p_err;
	if (p_err == OK && total_bytes > 0) {
		downloaded_bytes = total_bytes;
	}
	emit_signal("completed", (int)p_err);
}

void AssetOperation::_bind_methods() {
	ClassDB::bind_method(D_METHOD("is_done"), &AssetOperation::is_done);
	ClassDB::bind_method(D_METHOD("get_error"), &AssetOperation::get_error);
	ClassDB::bind_method(D_METHOD("get_downloaded_bytes"), &AssetOperation::get_downloaded_bytes);
	ClassDB::bind_method(D_METHOD("get_total_bytes"), &AssetOperation::get_total_bytes);
	ClassDB::bind_method(D_METHOD("get_progress"), &AssetOperation::get_progress);

	ADD_SIGNAL(MethodInfo("progress_changed", PropertyInfo(Variant::INT, "downloaded_bytes"), PropertyInfo(Variant::INT, "total_bytes")));
	ADD_SIGNAL(MethodInfo("completed", PropertyInfo(Variant::INT, "error")));
}

void AssetLoadRequest::_complete(const Ref<Resource> &p_res, Error p_err) {
	if (done) {
		return;
	}
	done = true;
	resource = p_res;
	error = p_err;
	emit_signal("completed", resource, (int)p_err);
}

void AssetLoadRequest::_bind_methods() {
	ClassDB::bind_method(D_METHOD("is_done"), &AssetLoadRequest::is_done);
	ClassDB::bind_method(D_METHOD("get_error"), &AssetLoadRequest::get_error);
	ClassDB::bind_method(D_METHOD("get_resource"), &AssetLoadRequest::get_resource);

	ADD_SIGNAL(MethodInfo("completed", PropertyInfo(Variant::OBJECT, "resource", PROPERTY_HINT_RESOURCE_TYPE, "Resource"), PropertyInfo(Variant::INT, "error")));
}

AssetManager::AssetManager() {
	singleton = this;
}

AssetManager::~AssetManager() {
	if (singleton == this) {
		singleton = nullptr;
	}
}

void AssetManager::_ensure_poll_connected() {
	if (poll_connected) {
		return;
	}
	SceneTree *st = SceneTree::get_singleton();
	if (st != nullptr) {
		st->connect("process_frame", callable_mp(this, &AssetManager::_on_process_frame));
		poll_connected = true;
	}
}

void AssetManager::_on_process_frame() {
	poll();
}

void AssetManager::poll() {
	downloader.poll();
}

void AssetManager::set_decryption_key(const String &p_hex_key) {
	String clean = p_hex_key.strip_edges().to_lower();
	if (clean.is_empty()) {
		decryption_key.clear();
		return;
	}
	ERR_FAIL_COND_MSG(!clean.is_valid_hex_number(false) || clean.length() != 64, "Invalid decryption key (must be 64 hex chars).");
	decryption_key = clean.hex_decode();
}

HashSet<String> AssetManager::_get_protected_cache_files() const {
	HashSet<String> protected_files;
	for (const KeyValue<String, MountedBundleRecord> &E : mounted_bundles) {
		if (!E.value.base_file.is_empty()) {
			protected_files.insert(E.value.base_file);
		}
		if (!E.value.delta_file.is_empty()) {
			protected_files.insert(E.value.delta_file);
		}
	}
	return protected_files;
}

String AssetManager::_resolve_local_file_path(const String &p_file) const {
	if (!local_bundle_dir.is_empty()) {
		String candidate = local_bundle_dir.path_join(p_file);
		if (FileAccess::exists(candidate)) {
			return candidate;
		}
	}
	return downloader.get_mount_path(p_file);
}

bool AssetManager::_can_use_delta_for_bundle(const AssetManifest::BundleInfo &p_info, String &r_base_file) const {
	if (!prefer_delta_patches || p_info.delta_file.is_empty() || p_info.delta_from_md5.is_empty()) {
		return false;
	}
	if (previous_manifest.is_null()) {
		return false;
	}
	AssetManifest::BundleInfo prev_info;
	if (!previous_manifest->get_bundle_info(p_info.name, prev_info)) {
		return false;
	}
	if (prev_info.md5 != p_info.delta_from_md5) {
		return false;
	}
	// Check if previous base pack is present locally (either in local_bundle_dir or cache).
	if (!local_bundle_dir.is_empty() && FileAccess::exists(local_bundle_dir.path_join(prev_info.file))) {
		r_base_file = prev_info.file;
		return true;
	}
	if (const_cast<BundleDownloader &>(downloader).has_valid_cached_file(prev_info.file, prev_info.md5)) {
		r_base_file = prev_info.file;
		return true;
	}
	return false;
}

Error AssetManager::_mount_pack_file(const String &p_mount_path, bool p_encrypted) {
	PackedData *pd = PackedData::get_singleton();
	ERR_FAIL_NULL_V(pd, ERR_UNAVAILABLE);
	if (pd->has_pack(p_mount_path)) {
		return OK;
	}
	Vector<uint8_t> key = p_encrypted ? decryption_key : Vector<uint8_t>();
	return pd->add_pack(p_mount_path, true, 0, key);
}

Ref<AssetOperation> AssetManager::initialize(const Dictionary &p_options) {
	Ref<AssetOperation> op;
	op.instantiate();

	if (p_options.has("mode")) {
		mode = (Mode)(int)p_options["mode"];
	} else if (Engine::get_singleton()->is_editor_hint()) {
		mode = MODE_EDITOR_DIRECT;
	} else {
		mode = MODE_OFFLINE;
	}

	prefer_delta_patches = p_options.get("prefer_delta_patches", true);
	auto_purge_stale_cache = p_options.get("auto_purge_stale_cache", true);
	local_bundle_dir = p_options.get("local_bundle_dir", "");
	manifest_path = p_options.get("manifest_path", "res://manifest.json");

	if (p_options.has("decryption_key")) {
		set_decryption_key(p_options["decryption_key"]);
	}

	PackedStringArray cdn_urls;
	if (p_options.has("cdn_urls")) {
		Variant v = p_options["cdn_urls"];
		if (v.get_type() == Variant::PACKED_STRING_ARRAY) {
			cdn_urls = v;
		} else if (v.get_type() == Variant::ARRAY) {
			Array arr = v;
			for (int i = 0; i < arr.size(); i++) {
				cdn_urls.push_back(arr[i]);
			}
		} else if (v.get_type() == Variant::STRING) {
			cdn_urls.push_back(v);
		}
	}

	String cache_dir = p_options.get("cache_dir", "user://godot_bundles");
	int64_t cache_max_bytes = (int64_t)p_options.get("cache_max_bytes", 150 * 1024 * 1024);
	int max_concurrency = (int)p_options.get("max_concurrency", 4);
	int retry_count = (int)p_options.get("retry_count", 3);

	downloader.configure(cdn_urls, cache_dir, cache_max_bytes, max_concurrency, retry_count);
	_ensure_poll_connected();

	// Load cached previous manifest if available (enables PACK_FILE_DELTA upgrades).
	String cached_manifest_path = "user://godot_bundles_manifest.json";
	if (FileAccess::exists(cached_manifest_path)) {
		previous_manifest.instantiate();
		if (previous_manifest->load_from_file(cached_manifest_path) != OK) {
			previous_manifest.unref();
		}
	}

	if (mode == MODE_EDITOR_DIRECT) {
		initialized = true;
		op->_complete(OK);
		return op;
	}

	if (mode == MODE_OFFLINE) {
		Ref<AssetManifest> m;
		m.instantiate();
		Error err = m->load_from_file(manifest_path);
		if (err != OK) {
			op->_complete(err);
			return op;
		}
		if (manifest.is_valid()) {
			previous_manifest = manifest;
		}
		manifest = m;
		initialized = true;
		op->_complete(OK);
		return op;
	}

	// MODE_ONLINE: fetch remote manifest.json (with optional fallback to local manifest).
	downloader.fetch_text("manifest.json", [this, op, cached_manifest_path](Error p_err, const String &p_text) {
		if (p_err != OK) {
			// Fallback to locally cached manifest when offline.
			if (previous_manifest.is_valid()) {
				manifest = previous_manifest;
				initialized = true;
				op->_complete(OK);
				return;
			}
			op->_complete(p_err);
			return;
		}

		Ref<AssetManifest> remote_manifest;
		remote_manifest.instantiate();
		Error parse_err = remote_manifest->parse_from_json(p_text);
		if (parse_err != OK) {
			op->_complete(parse_err);
			return;
		}

		manifest = remote_manifest;
		manifest->save_to_file(cached_manifest_path);

		if (auto_purge_stale_cache) {
			// Protect files needed by mounted bundles AND delta bases referenced by the new manifest.
			HashSet<String> keep = _get_protected_cache_files();
			if (previous_manifest.is_valid()) {
				Dictionary diff = manifest->diff_bundles(previous_manifest);
				PackedStringArray delta_list = diff["delta_eligible"];
				for (int i = 0; i < delta_list.size(); i++) {
					AssetManifest::BundleInfo prev_b;
					if (previous_manifest->get_bundle_info(delta_list[i], prev_b)) {
						keep.insert(prev_b.file);
					}
				}
			}
			downloader.purge_unused(manifest, keep);
		}

		initialized = true;
		op->_complete(OK);
	});

	return op;
}

Ref<AssetOperation> AssetManager::check_update() {
	Ref<AssetOperation> op;
	op.instantiate();

	if (mode != MODE_ONLINE) {
		op->_complete(OK);
		return op;
	}

	_ensure_poll_connected();
	downloader.fetch_text("manifest.json", [this, op](Error p_err, const String &p_text) {
		if (p_err != OK) {
			op->_complete(p_err);
			return;
		}
		Ref<AssetManifest> remote_manifest;
		remote_manifest.instantiate();
		Error parse_err = remote_manifest->parse_from_json(p_text);
		if (parse_err != OK) {
			op->_complete(parse_err);
			return;
		}
		if (manifest.is_valid()) {
			previous_manifest = manifest;
		}
		manifest = remote_manifest;
		manifest->save_to_file("user://godot_bundles_manifest.json");
		op->_complete(OK);
	});

	return op;
}

Ref<AssetOperation> AssetManager::_download_and_prepare_bundles(const PackedStringArray &p_bundles, bool p_auto_mount) {
	Ref<AssetOperation> op;
	op.instantiate();

	if (mode == MODE_EDITOR_DIRECT) {
		op->_complete(OK);
		return op;
	}

	if (manifest.is_null()) {
		op->_complete(ERR_UNCONFIGURED);
		return op;
	}

	PackedStringArray ordered = manifest->resolve_bundle_dependencies(p_bundles);
	if (ordered.is_empty()) {
		op->_complete(OK);
		return op;
	}

	struct DownloadItem {
		String bundle_name;
		String file;
		String md5;
		int64_t size = 0;
		bool is_delta = false;
	};
	Vector<DownloadItem> to_download;
	int64_t total_size = 0;

	for (int i = 0; i < ordered.size(); i++) {
		AssetManifest::BundleInfo info;
		if (!manifest->get_bundle_info(ordered[i], info)) {
			continue;
		}
		if (info.delivery == "builtin") {
			continue;
		}
		// Already present in local_bundle_dir?
		if (!local_bundle_dir.is_empty() && FileAccess::exists(local_bundle_dir.path_join(info.file))) {
			continue;
		}
		// Already valid in cache?
		if (downloader.has_valid_cached_file(info.file, info.md5)) {
			continue;
		}
		// Check if eligible for PACK_FILE_DELTA patch download!
		String delta_base_file;
		if (_can_use_delta_for_bundle(info, delta_base_file)) {
			active_delta_base_file[info.name] = delta_base_file;
			if (!downloader.has_valid_cached_file(info.delta_file, info.delta_md5)) {
				DownloadItem item;
				item.bundle_name = info.name;
				item.file = info.delta_file;
				item.md5 = info.delta_md5;
				item.size = info.delta_size;
				item.is_delta = true;
				to_download.push_back(item);
				total_size += info.delta_size;
			}
			continue;
		}

		// Full bundle download.
		DownloadItem item;
		item.bundle_name = info.name;
		item.file = info.file;
		item.md5 = info.md5;
		item.size = info.size;
		item.is_delta = false;
		to_download.push_back(item);
		total_size += info.size;
	}

	if (to_download.is_empty()) {
		if (p_auto_mount) {
			for (int i = 0; i < ordered.size(); i++) {
				Error merr = mount_bundle(ordered[i]);
				if (merr != OK) {
					op->_complete(merr);
					return op;
				}
			}
		}
		op->_complete(OK);
		return op;
	}

	if (mode == MODE_OFFLINE) {
		op->_complete(ERR_FILE_NOT_FOUND);
		return op;
	}

	// Evict cold cached bundles before downloading if needed.
	downloader.evict_lru_for_space(total_size, _get_protected_cache_files());

	struct BatchState {
		int remaining = 0;
		Error first_err = OK;
		int64_t total_bytes = 0;
		HashMap<String, int64_t> file_progress;
		PackedStringArray ordered_bundles;
		bool auto_mount = false;
	};
	std::shared_ptr<BatchState> state = std::make_shared<BatchState>();
	state->remaining = to_download.size();
	state->total_bytes = total_size;
	state->ordered_bundles = ordered;
	state->auto_mount = p_auto_mount;

	_ensure_poll_connected();

	for (int i = 0; i < to_download.size(); i++) {
		const DownloadItem &item = to_download[i];
		String fname = item.file;
		downloader.enqueue_download(
				item.file,
				item.md5,
				item.size,
				item.bundle_name,
				item.is_delta,
				[op, state, fname](int64_t p_dl, int64_t /*p_tot*/) {
					state->file_progress[fname] = p_dl;
					int64_t sum = 0;
					for (const KeyValue<String, int64_t> &E : state->file_progress) {
						sum += E.value;
					}
					op->_notify_progress(sum, state->total_bytes);
				},
				[this, op, state, fname, item_size = item.size](Error p_err, const String & /*p_mount_path*/) {
					if (p_err != OK && state->first_err == OK) {
						state->first_err = p_err;
					} else if (p_err == OK) {
						state->file_progress[fname] = item_size;
					}
					state->remaining--;
					if (state->remaining <= 0) {
						if (state->first_err == OK && state->auto_mount) {
							for (int j = 0; j < state->ordered_bundles.size(); j++) {
								Error merr = mount_bundle(state->ordered_bundles[j]);
								if (merr != OK) {
									op->_complete(merr);
									return;
								}
							}
						}
						op->_complete(state->first_err);
					}
				});
	}

	return op;
}

Ref<AssetOperation> AssetManager::download_by_tag(const String &p_tag) {
	if (mode == MODE_EDITOR_DIRECT || manifest.is_null()) {
		Ref<AssetOperation> op;
		op.instantiate();
		op->_complete(mode == MODE_EDITOR_DIRECT ? OK : ERR_UNCONFIGURED);
		return op;
	}
	return _download_and_prepare_bundles(manifest->get_bundles_by_tag(p_tag), false);
}

Ref<AssetOperation> AssetManager::download_bundles(const PackedStringArray &p_bundles) {
	return _download_and_prepare_bundles(p_bundles, false);
}

Ref<AssetOperation> AssetManager::ensure_asset(const String &p_asset_path) {
	if (mode == MODE_EDITOR_DIRECT || manifest.is_null()) {
		Ref<AssetOperation> op;
		op.instantiate();
		op->_complete(mode == MODE_EDITOR_DIRECT ? OK : ERR_UNCONFIGURED);
		return op;
	}
	String bname = manifest->get_bundle_for_asset(p_asset_path);
	if (bname.is_empty()) {
		Ref<AssetOperation> op;
		op.instantiate();
		op->_complete(OK);
		return op;
	}
	PackedStringArray arr;
	arr.push_back(bname);
	return _download_and_prepare_bundles(arr, true);
}

static void _on_ensure_asset_completed(int p_err, Ref<AssetLoadRequest> p_req, String p_path, String p_hint) {
	if (p_err != OK) {
		p_req->_complete(Ref<Resource>(), (Error)p_err);
		return;
	}
	Error lerr = OK;
	Ref<Resource> res = ResourceLoader::load(p_path, p_hint, ResourceFormatLoader::CACHE_MODE_REUSE, &lerr);
	p_req->_complete(res, res.is_valid() ? OK : (lerr != OK ? lerr : ERR_CANT_OPEN));
}

Ref<AssetLoadRequest> AssetManager::load_async(const String &p_asset_path, const String &p_type_hint) {
	Ref<AssetLoadRequest> req;
	req.instantiate();

	if (mode == MODE_EDITOR_DIRECT || manifest.is_null()) {
		Error err = OK;
		Ref<Resource> res = ResourceLoader::load(p_asset_path, p_type_hint, ResourceFormatLoader::CACHE_MODE_REUSE, &err);
		req->_complete(res, res.is_valid() ? OK : (err != OK ? err : ERR_CANT_OPEN));
		return req;
	}

	Ref<AssetOperation> ensure_op = ensure_asset(p_asset_path);
	if (ensure_op->is_done()) {
		if (ensure_op->get_error() != OK) {
			req->_complete(Ref<Resource>(), ensure_op->get_error());
		} else {
			Error err = OK;
			Ref<Resource> res = ResourceLoader::load(p_asset_path, p_type_hint, ResourceFormatLoader::CACHE_MODE_REUSE, &err);
			req->_complete(res, res.is_valid() ? OK : (err != OK ? err : ERR_CANT_OPEN));
		}
		return req;
	}

	ensure_op->connect("completed", callable_mp_static(&_on_ensure_asset_completed).bind(req, p_asset_path, p_type_hint), CONNECT_ONE_SHOT);

	return req;
}

Error AssetManager::mount_bundle(const String &p_bundle_name) {
	if (mode == MODE_EDITOR_DIRECT) {
		return OK;
	}
	if (manifest.is_null()) {
		return ERR_UNCONFIGURED;
	}
	if (mounted_bundles.has(p_bundle_name)) {
		return OK;
	}

	AssetManifest::BundleInfo info;
	if (!manifest->get_bundle_info(p_bundle_name, info)) {
		return ERR_DOES_NOT_EXIST;
	}
	if (info.delivery == "builtin") {
		return OK;
	}

	// Mount dependencies first.
	for (int i = 0; i < info.deps.size(); i++) {
		Error derr = mount_bundle(info.deps[i]);
		if (derr != OK) {
			return derr;
		}
	}

	bool use_enc = info.encrypted || info.encrypt_directory;
	MountedBundleRecord rec;
	rec.bundle_name = p_bundle_name;

	// Check if mounting via base + PACK_FILE_DELTA patch.
	String delta_base_file;
	HashMap<String, String>::ConstIterator DeltaIt = active_delta_base_file.find(p_bundle_name);
	if (DeltaIt) {
		delta_base_file = DeltaIt->value;
	} else {
		_can_use_delta_for_bundle(info, delta_base_file);
	}

	bool full_exists = (!local_bundle_dir.is_empty() && FileAccess::exists(local_bundle_dir.path_join(info.file))) ||
			downloader.has_valid_cached_file(info.file, info.md5);

	if (!full_exists && !delta_base_file.is_empty() && !info.delta_file.is_empty()) {
		String base_mount = _resolve_local_file_path(delta_base_file);
		String delta_mount = _resolve_local_file_path(info.delta_file);
		Error berr = _mount_pack_file(base_mount, use_enc);
		if (berr != OK) {
			return berr;
		}
		Error derr = _mount_pack_file(delta_mount, use_enc);
		if (derr != OK) {
			PackedData::get_singleton()->remove_pack(base_mount);
			return derr;
		}
		rec.base_file = delta_base_file;
		rec.base_mount_path = base_mount;
		rec.delta_file = info.delta_file;
		rec.delta_mount_path = delta_mount;
		downloader.touch_cached_file(delta_base_file);
		downloader.touch_cached_file(info.delta_file);
	} else {
		String full_mount = _resolve_local_file_path(info.file);
		Error ferr = _mount_pack_file(full_mount, use_enc);
		if (ferr != OK) {
			return ferr;
		}
		rec.base_file = info.file;
		rec.base_mount_path = full_mount;
		downloader.touch_cached_file(info.file);
	}

	mounted_bundles[p_bundle_name] = rec;
	return OK;
}

Error AssetManager::unload_bundle(const String &p_bundle_name) {
	HashMap<String, MountedBundleRecord>::Iterator E = mounted_bundles.find(p_bundle_name);
	if (!E) {
		return ERR_DOES_NOT_EXIST;
	}
	MountedBundleRecord rec = E->value;
	mounted_bundles.erase(p_bundle_name);

	PackedData *pd = PackedData::get_singleton();
	if (pd != nullptr) {
		if (!rec.delta_mount_path.is_empty()) {
			pd->remove_pack(rec.delta_mount_path);
		}
		if (!rec.base_mount_path.is_empty()) {
			pd->remove_pack(rec.base_mount_path);
		}
	}
	return OK;
}

PackedStringArray AssetManager::get_mounted_bundles() const {
	PackedStringArray ret;
	for (const KeyValue<String, MountedBundleRecord> &E : mounted_bundles) {
		ret.push_back(E.key);
	}
	ret.sort();
	return ret;
}

void AssetManager::clear_cache() {
	downloader.clear_all_cache(_get_protected_cache_files());
}

void AssetManager::_bind_methods() {
	ClassDB::bind_method(D_METHOD("initialize", "options"), &AssetManager::initialize, DEFVAL(Dictionary()));
	ClassDB::bind_method(D_METHOD("check_update"), &AssetManager::check_update);
	ClassDB::bind_method(D_METHOD("download_by_tag", "tag"), &AssetManager::download_by_tag);
	ClassDB::bind_method(D_METHOD("download_bundles", "bundles"), &AssetManager::download_bundles);
	ClassDB::bind_method(D_METHOD("ensure_asset", "asset_path"), &AssetManager::ensure_asset);
	ClassDB::bind_method(D_METHOD("load_async", "asset_path", "type_hint"), &AssetManager::load_async, DEFVAL(String()));
	ClassDB::bind_method(D_METHOD("mount_bundle", "bundle_name"), &AssetManager::mount_bundle);
	ClassDB::bind_method(D_METHOD("unload_bundle", "bundle_name"), &AssetManager::unload_bundle);
	ClassDB::bind_method(D_METHOD("is_bundle_mounted", "bundle_name"), &AssetManager::is_bundle_mounted);
	ClassDB::bind_method(D_METHOD("get_mounted_bundles"), &AssetManager::get_mounted_bundles);
	ClassDB::bind_method(D_METHOD("get_mode"), &AssetManager::get_mode);
	ClassDB::bind_method(D_METHOD("is_initialized"), &AssetManager::is_initialized);
	ClassDB::bind_method(D_METHOD("get_manifest"), &AssetManager::get_manifest);
	ClassDB::bind_method(D_METHOD("set_decryption_key", "hex_key"), &AssetManager::set_decryption_key);
	ClassDB::bind_method(D_METHOD("clear_cache"), &AssetManager::clear_cache);
	ClassDB::bind_method(D_METHOD("poll"), &AssetManager::poll);

	BIND_ENUM_CONSTANT(MODE_EDITOR_DIRECT);
	BIND_ENUM_CONSTANT(MODE_OFFLINE);
	BIND_ENUM_CONSTANT(MODE_ONLINE);
}
