/**************************************************************************/
/*  bundle_downloader.h                                                   */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             IGODOT ENGINE                              */
/**************************************************************************/

#pragma once

#include "asset_manifest.h"

#include "core/io/file_access.h"
#include "core/io/http_client.h"
#include "core/templates/hash_map.h"
#include "core/templates/hash_set.h"
#include "core/templates/vector.h"

#include <functional>

class BundleDownloader {
public:
	struct CacheEntry {
		String file;
		String md5;
		int64_t size = 0;
		uint64_t last_used_ts = 0;
		String bundle_name;
		bool is_delta = false;
	};

	using TextCallback = std::function<void(Error, const String &)>;
	using FileProgressCallback = std::function<void(int64_t, int64_t)>;
	using FileDoneCallback = std::function<void(Error, const String &)>;

private:
	struct DownloadTask {
		String file;
		String expected_md5;
		int64_t expected_size = 0;
		String bundle_name;
		bool is_delta = false;

		int cdn_index = 0;
		int retries_left = 3;
		int64_t downloaded_bytes = 0;
		int64_t total_bytes = 0;
		bool active = false;

		// Native HTTPClient state
		Ref<HTTPClient> client;
		Ref<FileAccess> out_file;
		String parsed_host;
		int parsed_port = 80;
		bool parsed_tls = false;
		String parsed_path;
		bool request_sent = false;
		bool response_headers_read = false;

		// MiniGame download task handle
		int mg_task_id = 0;

		Vector<FileProgressCallback> progress_cbs;
		Vector<FileDoneCallback> done_cbs;
	};

	struct TextFetchTask {
		String rel_url;
		int cdn_index = 0;
		int retries_left = 2;
		Ref<HTTPClient> client;
		String parsed_host;
		int parsed_port = 80;
		bool parsed_tls = false;
		String parsed_path;
		bool request_sent = false;
		bool response_headers_read = false;
		PackedByteArray body;
		TextCallback cb;
	};

	PackedStringArray cdn_urls;
	String cache_dir = "user://godot_bundles";
	String index_path = "user://godot_bundles_cache_index.json";
	int64_t cache_max_bytes = 150 * 1024 * 1024;
	int max_concurrency = 4;
	int retry_count = 3;

	HashMap<String, CacheEntry> cache_index;
	Vector<DownloadTask *> queue;
	Vector<TextFetchTask *> text_tasks;

	static bool _parse_url(const String &p_url, String &r_host, int &r_port, bool &r_tls, String &r_path);
	String _build_url(int p_cdn_index, const String &p_rel_file) const;
	String _get_disk_path(const String &p_file) const;
	bool _disk_file_exists(const String &p_file) const;
	void _disk_file_remove(const String &p_file) const;
	bool _disk_file_rename(const String &p_from, const String &p_to) const;
	int64_t _disk_file_size(const String &p_file) const;
	String _compute_file_md5(const String &p_file) const;

	void _load_cache_index();
	void _save_cache_index() const;
	int64_t _get_total_cache_bytes() const;

	void _start_download_task(DownloadTask *p_task);
	bool _poll_download_task(DownloadTask *p_task);
	void _finish_download_task(DownloadTask *p_task, Error p_err);

	void _start_text_task(TextFetchTask *p_task);
	bool _poll_text_task(TextFetchTask *p_task);

public:
	void configure(const PackedStringArray &p_cdn_urls, const String &p_cache_dir, int64_t p_cache_max_bytes, int p_max_concurrency, int p_retry_count);

	bool has_valid_cached_file(const String &p_file, const String &p_expected_md5);
	String get_mount_path(const String &p_file) const;
	void touch_cached_file(const String &p_file);

	void evict_lru_for_space(int64_t p_needed_bytes, const HashSet<String> &p_protected_files);
	int purge_unused(const Ref<AssetManifest> &p_manifest, const HashSet<String> &p_protected_files);
	void clear_all_cache(const HashSet<String> &p_protected_files);

	void enqueue_download(const String &p_file, const String &p_expected_md5, int64_t p_expected_size, const String &p_bundle_name, bool p_is_delta, FileProgressCallback p_progress_cb, FileDoneCallback p_done_cb);
	void fetch_text(const String &p_rel_url, TextCallback p_cb);

	void poll();
	bool is_busy() const { return !queue.is_empty() || !text_tasks.is_empty(); }

	~BundleDownloader();
};
