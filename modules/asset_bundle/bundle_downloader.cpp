/**************************************************************************/
/*  bundle_downloader.cpp                                                 */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             IGODOT ENGINE                              */
/**************************************************************************/

#include "bundle_downloader.h"

#include "core/crypto/crypto_core.h"
#include "core/io/dir_access.h"
#include "core/io/json.h"
#include "core/os/os.h"
#include "core/os/time.h"

#if defined(WECHAT_ENABLED) || defined(DOUYIN_ENABLED)
#include "platform/wechat/file_access_minigame_pack.h"
#endif

bool BundleDownloader::_parse_url(const String &p_url, String &r_host, int &r_port, bool &r_tls, String &r_path) {
	String url = p_url.strip_edges();
	r_tls = false;
	r_port = 80;

	if (url.begins_with("https://")) {
		r_tls = true;
		r_port = 443;
		url = url.substr(8);
	} else if (url.begins_with("http://")) {
		r_tls = false;
		r_port = 80;
		url = url.substr(7);
	} else {
		return false;
	}

	int slash_idx = url.find_char('/');
	String host_port;
	if (slash_idx >= 0) {
		host_port = url.substr(0, slash_idx);
		r_path = url.substr(slash_idx);
	} else {
		host_port = url;
		r_path = "/";
	}

	int colon_idx = host_port.rfind_char(':');
	if (colon_idx > 0) {
		r_host = host_port.substr(0, colon_idx);
		r_port = host_port.substr(colon_idx + 1).to_int();
	} else {
		r_host = host_port;
	}

	return !r_host.is_empty();
}

String BundleDownloader::_build_url(int p_cdn_index, const String &p_rel_file) const {
	if (cdn_urls.is_empty() || p_cdn_index < 0 || p_cdn_index >= cdn_urls.size()) {
		return String();
	}
	String base = cdn_urls[p_cdn_index].trim_suffix("/");
	String rel = p_rel_file.trim_prefix("/");
	return base + "/" + rel;
}

String BundleDownloader::_get_disk_path(const String &p_file) const {
	return cache_dir.path_join(p_file);
}

String BundleDownloader::get_mount_path(const String &p_file) const {
#if defined(WECHAT_ENABLED) || defined(DOUYIN_ENABLED)
	return String(PackedSourceMiniGame::PREFIX) + p_file;
#else
	return _get_disk_path(p_file);
#endif
}

bool BundleDownloader::_disk_file_exists(const String &p_file) const {
#if defined(WECHAT_ENABLED) || defined(DOUYIN_ENABLED)
	CharString utf8 = p_file.utf8();
	return godot_mg_bundle_exists(utf8.get_data()) != 0;
#else
	return FileAccess::exists(_get_disk_path(p_file));
#endif
}

void BundleDownloader::_disk_file_remove(const String &p_file) const {
#if defined(WECHAT_ENABLED) || defined(DOUYIN_ENABLED)
	CharString utf8 = p_file.utf8();
	godot_mg_bundle_remove(utf8.get_data());
#else
	String p = _get_disk_path(p_file);
	if (FileAccess::exists(p)) {
		DirAccess::remove_absolute(p);
	}
#endif
}

bool BundleDownloader::_disk_file_rename(const String &p_from, const String &p_to) const {
#if defined(WECHAT_ENABLED) || defined(DOUYIN_ENABLED)
	CharString f8 = p_from.utf8();
	CharString t8 = p_to.utf8();
	return godot_mg_bundle_rename(f8.get_data(), t8.get_data()) != 0;
#else
	String from_p = _get_disk_path(p_from);
	String to_p = _get_disk_path(p_to);
	if (FileAccess::exists(to_p)) {
		DirAccess::remove_absolute(to_p);
	}
	return DirAccess::rename_absolute(from_p, to_p) == OK;
#endif
}

int64_t BundleDownloader::_disk_file_size(const String &p_file) const {
#if defined(WECHAT_ENABLED) || defined(DOUYIN_ENABLED)
	CharString utf8 = p_file.utf8();
	return (int64_t)godot_mg_bundle_size(utf8.get_data());
#else
	Ref<FileAccess> f = FileAccess::open(_get_disk_path(p_file), FileAccess::READ);
	return f.is_valid() ? (int64_t)f->get_length() : -1;
#endif
}

String BundleDownloader::_compute_file_md5(const String &p_file) const {
#if defined(WECHAT_ENABLED) || defined(DOUYIN_ENABLED)
	Ref<FileAccess> f = FileAccessMiniGamePack::open_mgpack(String(PackedSourceMiniGame::PREFIX) + p_file);
	if (f.is_null()) {
		return String();
	}
	CryptoCore::MD5Context ctx;
	ctx.start();
	uint8_t buf[65536];
	while (!f->eof_reached()) {
		uint64_t got = f->get_buffer(buf, sizeof(buf));
		if (got > 0) {
			ctx.update(buf, (size_t)got);
		} else {
			break;
		}
	}
	unsigned char hash[16];
	ctx.finish(hash);
	return String::hex_encode_buffer(hash, 16);
#else
	return FileAccess::get_md5(_get_disk_path(p_file));
#endif
}

void BundleDownloader::_load_cache_index() {
	cache_index.clear();
	if (!FileAccess::exists(index_path)) {
		return;
	}
	String text = FileAccess::get_file_as_string(index_path);
	Variant parsed = JSON::parse_string(text);
	if (parsed.get_type() != Variant::DICTIONARY) {
		return;
	}
	Dictionary root = parsed;
	Array keys = root.keys();
	for (int i = 0; i < keys.size(); i++) {
		String fname = keys[i];
		Dictionary d = root[fname];
		CacheEntry e;
		e.file = fname;
		e.md5 = d.get("md5", "");
		e.size = (int64_t)d.get("size", 0);
		e.last_used_ts = (uint64_t)(int64_t)d.get("last_used_ts", 0);
		e.bundle_name = d.get("bundle_name", "");
		e.is_delta = d.get("is_delta", false);
		cache_index[fname] = e;
	}
}

void BundleDownloader::_save_cache_index() const {
	Dictionary root;
	for (const KeyValue<String, CacheEntry> &E : cache_index) {
		Dictionary d;
		d["md5"] = E.value.md5;
		d["size"] = E.value.size;
		d["last_used_ts"] = (int64_t)E.value.last_used_ts;
		d["bundle_name"] = E.value.bundle_name;
		d["is_delta"] = E.value.is_delta;
		root[E.key] = d;
	}
	Ref<FileAccess> f = FileAccess::open(index_path, FileAccess::WRITE);
	if (f.is_valid()) {
		f->store_string(JSON::stringify(root, "\t", true));
	}
}

int64_t BundleDownloader::_get_total_cache_bytes() const {
	int64_t total = 0;
	for (const KeyValue<String, CacheEntry> &E : cache_index) {
		total += E.value.size;
	}
	return total;
}

void BundleDownloader::configure(const PackedStringArray &p_cdn_urls, const String &p_cache_dir, int64_t p_cache_max_bytes, int p_max_concurrency, int p_retry_count) {
	cdn_urls = p_cdn_urls;
	if (!p_cache_dir.is_empty()) {
		cache_dir = p_cache_dir;
	}
	if (p_cache_max_bytes > 0) {
		cache_max_bytes = p_cache_max_bytes;
	}
	max_concurrency = CLAMP(p_max_concurrency, 1, 16);
	retry_count = CLAMP(p_retry_count, 0, 10);

#if !defined(WECHAT_ENABLED) && !defined(DOUYIN_ENABLED)
	DirAccess::make_dir_recursive_absolute(cache_dir);
#endif
	_load_cache_index();
}

bool BundleDownloader::has_valid_cached_file(const String &p_file, const String &p_expected_md5) {
	if (!_disk_file_exists(p_file)) {
		cache_index.erase(p_file);
		return false;
	}
	HashMap<String, CacheEntry>::Iterator E = cache_index.find(p_file);
	if (E && !p_expected_md5.is_empty() && E->value.md5 == p_expected_md5) {
		E->value.last_used_ts = (uint64_t)Time::get_singleton()->get_unix_time_from_system();
		return true;
	}
	// Verify MD5 on disk if not indexed or hash differs.
	if (!p_expected_md5.is_empty()) {
		String actual_md5 = _compute_file_md5(p_file);
		if (actual_md5 == p_expected_md5) {
			CacheEntry ce;
			ce.file = p_file;
			ce.md5 = actual_md5;
			ce.size = MAX((int64_t)0, _disk_file_size(p_file));
			ce.last_used_ts = (uint64_t)Time::get_singleton()->get_unix_time_from_system();
			cache_index[p_file] = ce;
			_save_cache_index();
			return true;
		}
		// Corrupted file on disk: remove it so caller re-downloads.
		_disk_file_remove(p_file);
		cache_index.erase(p_file);
		_save_cache_index();
		return false;
	}
	return true;
}

void BundleDownloader::touch_cached_file(const String &p_file) {
	HashMap<String, CacheEntry>::Iterator E = cache_index.find(p_file);
	if (E) {
		E->value.last_used_ts = (uint64_t)Time::get_singleton()->get_unix_time_from_system();
	}
}

void BundleDownloader::evict_lru_for_space(int64_t p_needed_bytes, const HashSet<String> &p_protected_files) {
	if (cache_max_bytes <= 0) {
		return;
	}
	int64_t current = _get_total_cache_bytes();
	if (current + p_needed_bytes <= cache_max_bytes) {
		return;
	}

	Vector<CacheEntry> candidates;
	for (const KeyValue<String, CacheEntry> &E : cache_index) {
		if (!p_protected_files.has(E.key)) {
			candidates.push_back(E.value);
		}
	}

	// Sort oldest last_used_ts first.
	struct LRUComparator {
		bool operator()(const CacheEntry &p_a, const CacheEntry &p_b) const {
			return p_a.last_used_ts < p_b.last_used_ts;
		}
	};
	candidates.sort_custom<LRUComparator>();

	bool dirty = false;
	for (int i = 0; i < candidates.size() && (current + p_needed_bytes > cache_max_bytes); i++) {
		const CacheEntry &c = candidates[i];
		_disk_file_remove(c.file);
		cache_index.erase(c.file);
		current -= c.size;
		dirty = true;
	}
	if (dirty) {
		_save_cache_index();
	}
}

int BundleDownloader::purge_unused(const Ref<AssetManifest> &p_manifest, const HashSet<String> &p_protected_files) {
	if (p_manifest.is_null()) {
		return 0;
	}
	HashSet<String> valid_files;
	const HashMap<String, AssetManifest::BundleInfo> &bmap = p_manifest->get_bundles_map();
	for (const KeyValue<String, AssetManifest::BundleInfo> &E : bmap) {
		if (!E.value.file.is_empty()) {
			valid_files.insert(E.value.file);
		}
		if (!E.value.delta_file.is_empty()) {
			valid_files.insert(E.value.delta_file);
		}
	}

	Vector<String> to_remove;
	for (const KeyValue<String, CacheEntry> &E : cache_index) {
		if (!valid_files.has(E.key) && !p_protected_files.has(E.key)) {
			to_remove.push_back(E.key);
		}
	}

	for (int i = 0; i < to_remove.size(); i++) {
		_disk_file_remove(to_remove[i]);
		cache_index.erase(to_remove[i]);
	}
	if (!to_remove.is_empty()) {
		_save_cache_index();
	}
	return to_remove.size();
}

void BundleDownloader::clear_all_cache(const HashSet<String> &p_protected_files) {
	Vector<String> to_remove;
	for (const KeyValue<String, CacheEntry> &E : cache_index) {
		if (!p_protected_files.has(E.key)) {
			to_remove.push_back(E.key);
		}
	}
	for (int i = 0; i < to_remove.size(); i++) {
		_disk_file_remove(to_remove[i]);
		cache_index.erase(to_remove[i]);
	}
	_save_cache_index();
}

void BundleDownloader::enqueue_download(const String &p_file, const String &p_expected_md5, int64_t p_expected_size, const String &p_bundle_name, bool p_is_delta, FileProgressCallback p_progress_cb, FileDoneCallback p_done_cb) {
	// Deduplicate in-flight downloads for the same file.
	for (int i = 0; i < queue.size(); i++) {
		if (queue[i]->file == p_file) {
			if (p_progress_cb) {
				queue[i]->progress_cbs.push_back(p_progress_cb);
			}
			if (p_done_cb) {
				queue[i]->done_cbs.push_back(p_done_cb);
			}
			return;
		}
	}

	DownloadTask *task = memnew(DownloadTask);
	task->file = p_file;
	task->expected_md5 = p_expected_md5;
	task->expected_size = p_expected_size;
	task->total_bytes = p_expected_size;
	task->bundle_name = p_bundle_name;
	task->is_delta = p_is_delta;
	task->retries_left = retry_count;
	if (p_progress_cb) {
		task->progress_cbs.push_back(p_progress_cb);
	}
	if (p_done_cb) {
		task->done_cbs.push_back(p_done_cb);
	}
	queue.push_back(task);
}

void BundleDownloader::_start_download_task(DownloadTask *p_task) {
	String url = _build_url(p_task->cdn_index, p_task->file);
	if (url.is_empty()) {
		_finish_download_task(p_task, ERR_INVALID_PARAMETER);
		return;
	}

	p_task->active = true;
	p_task->downloaded_bytes = 0;

#if defined(WECHAT_ENABLED) || defined(DOUYIN_ENABLED)
	String tmp_rel = p_task->file + ".tmp";
	CharString u8 = url.utf8();
	CharString r8 = tmp_rel.utf8();
	p_task->mg_task_id = godot_mg_bundle_download(u8.get_data(), r8.get_data());
	if (p_task->mg_task_id <= 0) {
		_finish_download_task(p_task, ERR_CANT_CONNECT);
	}
#else
	if (!_parse_url(url, p_task->parsed_host, p_task->parsed_port, p_task->parsed_tls, p_task->parsed_path)) {
		_finish_download_task(p_task, ERR_INVALID_PARAMETER);
		return;
	}

	p_task->client = Ref<HTTPClient>(HTTPClient::create());
	p_task->request_sent = false;
	p_task->response_headers_read = false;

	String tmp_disk = _get_disk_path(p_task->file + ".tmp");
	DirAccess::make_dir_recursive_absolute(tmp_disk.get_base_dir());
	p_task->out_file = FileAccess::open(tmp_disk, FileAccess::WRITE);
	if (p_task->out_file.is_null()) {
		_finish_download_task(p_task, ERR_CANT_CREATE);
		return;
	}

	Ref<TLSOptions> tls_opts = p_task->parsed_tls ? TLSOptions::client() : Ref<TLSOptions>();
	Error err = p_task->client->connect_to_host(p_task->parsed_host, p_task->parsed_port, tls_opts);
	if (err != OK) {
		_finish_download_task(p_task, err);
	}
#endif
}

bool BundleDownloader::_poll_download_task(DownloadTask *p_task) {
	bool failed = false;
	bool succeeded = false;

#if defined(WECHAT_ENABLED) || defined(DOUYIN_ENABLED)
	int received = 0;
	int total = 0;
	int state = godot_mg_bundle_download_poll(p_task->mg_task_id, &received, &total);
	if (received != p_task->downloaded_bytes || (total > 0 && total != p_task->total_bytes)) {
		p_task->downloaded_bytes = received;
		if (total > 0) {
			p_task->total_bytes = total;
		}
		for (int i = 0; i < p_task->progress_cbs.size(); i++) {
			p_task->progress_cbs[i](p_task->downloaded_bytes, p_task->total_bytes);
		}
	}
	if (state == 1) {
		godot_mg_bundle_download_free(p_task->mg_task_id);
		p_task->mg_task_id = 0;
		succeeded = true;
	} else if (state < 0) {
		godot_mg_bundle_download_free(p_task->mg_task_id);
		p_task->mg_task_id = 0;
		failed = true;
	}
#else
	if (p_task->client.is_null()) {
		failed = true;
	} else {
		p_task->client->poll();
		HTTPClient::Status st = p_task->client->get_status();
		if (st == HTTPClient::STATUS_CONNECTED && !p_task->request_sent) {
			Vector<String> headers;
			headers.push_back("User-Agent: iGodot-AssetManager/1.0");
			Error req_err = p_task->client->request(HTTPClient::METHOD_GET, p_task->parsed_path, headers, nullptr, 0);
			if (req_err != OK) {
				failed = true;
			} else {
				p_task->request_sent = true;
			}
		} else if (st == HTTPClient::STATUS_BODY) {
			if (!p_task->response_headers_read) {
				p_task->response_headers_read = true;
				int code = p_task->client->get_response_code();
				if (code < 200 || code >= 300) {
					failed = true;
				} else {
					int64_t clen = p_task->client->get_response_body_length();
					if (clen > 0) {
						p_task->total_bytes = clen;
					}
				}
			}
			if (!failed) {
				PackedByteArray chunk = p_task->client->read_response_body_chunk();
				if (!chunk.is_empty()) {
					p_task->out_file->store_buffer(chunk.ptr(), chunk.size());
					p_task->downloaded_bytes += chunk.size();
					for (int i = 0; i < p_task->progress_cbs.size(); i++) {
						p_task->progress_cbs[i](p_task->downloaded_bytes, p_task->total_bytes);
					}
				}
			}
		} else if (st == HTTPClient::STATUS_CONNECTED && p_task->request_sent && p_task->response_headers_read) {
			succeeded = true;
		} else if (st == HTTPClient::STATUS_DISCONNECTED || st == HTTPClient::STATUS_CANT_CONNECT || st == HTTPClient::STATUS_CANT_RESOLVE || st == HTTPClient::STATUS_CONNECTION_ERROR || st == HTTPClient::STATUS_TLS_HANDSHAKE_ERROR) {
			if (p_task->response_headers_read && p_task->downloaded_bytes > 0 && (p_task->total_bytes <= 0 || p_task->downloaded_bytes >= p_task->total_bytes)) {
				succeeded = true;
			} else {
				failed = true;
			}
		}
	}
#endif

	if (succeeded) {
		p_task->out_file.unref();
		p_task->client.unref();

		String tmp_rel = p_task->file + ".tmp";
		if (!p_task->expected_md5.is_empty()) {
			String actual_md5 = _compute_file_md5(tmp_rel);
			if (actual_md5 != p_task->expected_md5) {
				_disk_file_remove(tmp_rel);
				failed = true;
			}
		}
		if (!failed) {
			if (!_disk_file_rename(tmp_rel, p_task->file)) {
				_disk_file_remove(tmp_rel);
				failed = true;
			} else {
				CacheEntry ce;
				ce.file = p_task->file;
				ce.md5 = p_task->expected_md5.is_empty() ? _compute_file_md5(p_task->file) : p_task->expected_md5;
				ce.size = MAX((int64_t)0, _disk_file_size(p_task->file));
				ce.last_used_ts = (uint64_t)Time::get_singleton()->get_unix_time_from_system();
				ce.bundle_name = p_task->bundle_name;
				ce.is_delta = p_task->is_delta;
				cache_index[p_task->file] = ce;
				_save_cache_index();

				_finish_download_task(p_task, OK);
				return true;
			}
		}
	}

	if (failed) {
		p_task->out_file.unref();
		p_task->client.unref();
		_disk_file_remove(p_task->file + ".tmp");

		if (p_task->retries_left > 0) {
			p_task->retries_left--;
			if (cdn_urls.size() > 1) {
				p_task->cdn_index = (p_task->cdn_index + 1) % cdn_urls.size();
			}
			_start_download_task(p_task);
			return false;
		}
		_finish_download_task(p_task, ERR_CANT_CONNECT);
		return true;
	}

	return false;
}

void BundleDownloader::_finish_download_task(DownloadTask *p_task, Error p_err) {
	String mount_path = (p_err == OK) ? get_mount_path(p_task->file) : String();
	for (int i = 0; i < p_task->done_cbs.size(); i++) {
		p_task->done_cbs[i](p_err, mount_path);
	}
}

void BundleDownloader::fetch_text(const String &p_rel_url, TextCallback p_cb) {
	TextFetchTask *t = memnew(TextFetchTask);
	t->rel_url = p_rel_url;
	t->retries_left = retry_count;
	t->cb = p_cb;
	text_tasks.push_back(t);
	_start_text_task(t);
}

void BundleDownloader::_start_text_task(TextFetchTask *p_task) {
	String url = _build_url(p_task->cdn_index, p_task->rel_url);
	if (url.is_empty() || !_parse_url(url, p_task->parsed_host, p_task->parsed_port, p_task->parsed_tls, p_task->parsed_path)) {
		if (p_task->cb) {
			p_task->cb(ERR_INVALID_PARAMETER, String());
		}
		p_task->client.unref();
		return;
	}

	p_task->client = Ref<HTTPClient>(HTTPClient::create());
	p_task->request_sent = false;
	p_task->response_headers_read = false;
	p_task->body.clear();

	Ref<TLSOptions> tls_opts = p_task->parsed_tls ? TLSOptions::client() : Ref<TLSOptions>();
	Error err = p_task->client->connect_to_host(p_task->parsed_host, p_task->parsed_port, tls_opts);
	if (err != OK) {
		p_task->client.unref();
	}
}

bool BundleDownloader::_poll_text_task(TextFetchTask *p_task) {
	bool failed = false;
	bool done = false;

	if (p_task->client.is_null()) {
		failed = true;
	} else {
		p_task->client->poll();
		HTTPClient::Status st = p_task->client->get_status();
		if (st == HTTPClient::STATUS_CONNECTED && !p_task->request_sent) {
			Vector<String> headers;
			headers.push_back("User-Agent: iGodot-AssetManager/1.0");
			if (p_task->client->request(HTTPClient::METHOD_GET, p_task->parsed_path, headers, nullptr, 0) != OK) {
				failed = true;
			} else {
				p_task->request_sent = true;
			}
		} else if (st == HTTPClient::STATUS_BODY) {
			if (!p_task->response_headers_read) {
				p_task->response_headers_read = true;
				int code = p_task->client->get_response_code();
				if (code < 200 || code >= 300) {
					failed = true;
				}
			}
			if (!failed) {
				PackedByteArray chunk = p_task->client->read_response_body_chunk();
				if (!chunk.is_empty()) {
					p_task->body.append_array(chunk);
				}
			}
		} else if (st == HTTPClient::STATUS_CONNECTED && p_task->request_sent && p_task->response_headers_read) {
			done = true;
		} else if (st == HTTPClient::STATUS_DISCONNECTED || st == HTTPClient::STATUS_CANT_CONNECT || st == HTTPClient::STATUS_CANT_RESOLVE || st == HTTPClient::STATUS_CONNECTION_ERROR || st == HTTPClient::STATUS_TLS_HANDSHAKE_ERROR) {
			if (p_task->response_headers_read && !p_task->body.is_empty()) {
				done = true;
			} else {
				failed = true;
			}
		}
	}

	if (done) {
		String text = String::utf8((const char *)p_task->body.ptr(), p_task->body.size());
		p_task->client.unref();
		if (p_task->cb) {
			p_task->cb(OK, text);
		}
		return true;
	}

	if (failed) {
		p_task->client.unref();
		if (p_task->retries_left > 0) {
			p_task->retries_left--;
			if (cdn_urls.size() > 1) {
				p_task->cdn_index = (p_task->cdn_index + 1) % cdn_urls.size();
			}
			_start_text_task(p_task);
			return false;
		}
		if (p_task->cb) {
			p_task->cb(ERR_CANT_CONNECT, String());
		}
		return true;
	}

	return false;
}

void BundleDownloader::poll() {
	// Poll text fetch tasks.
	for (int i = text_tasks.size() - 1; i >= 0; i--) {
		if (_poll_text_task(text_tasks[i])) {
			memdelete(text_tasks[i]);
			text_tasks.remove_at(i);
		}
	}

	// Count active downloads and launch queued tasks up to max_concurrency.
	int active_count = 0;
	for (int i = 0; i < queue.size(); i++) {
		if (queue[i]->active) {
			active_count++;
		}
	}
	for (int i = 0; i < queue.size() && active_count < max_concurrency; i++) {
		if (!queue[i]->active) {
			_start_download_task(queue[i]);
			active_count++;
		}
	}

	// Poll active download tasks.
	for (int i = queue.size() - 1; i >= 0; i--) {
		if (queue[i]->active) {
			if (_poll_download_task(queue[i])) {
				memdelete(queue[i]);
				queue.remove_at(i);
			}
		}
	}
}

BundleDownloader::~BundleDownloader() {
	for (int i = 0; i < queue.size(); i++) {
#if defined(WECHAT_ENABLED) || defined(DOUYIN_ENABLED)
		if (queue[i]->mg_task_id > 0) {
			godot_mg_bundle_download_free(queue[i]->mg_task_id);
		}
#endif
		memdelete(queue[i]);
	}
	queue.clear();

	for (int i = 0; i < text_tasks.size(); i++) {
		memdelete(text_tasks[i]);
	}
	text_tasks.clear();
}
