/**************************************************************************/
/*  asset_manifest.h                                                      */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             IGODOT ENGINE                              */
/**************************************************************************/

#pragma once

#include "core/object/ref_counted.h"
#include "core/templates/hash_map.h"
#include "core/templates/hash_set.h"

class AssetManifest : public RefCounted {
	GDCLASS(AssetManifest, RefCounted);

public:
	struct BundleInfo {
		String name;
		String file;
		String md5;
		int64_t size = 0;
		String delivery = "remote_cdn";
		bool encrypted = false;
		bool encrypt_directory = false;
		String delta_from_md5;
		String delta_file;
		String delta_md5;
		int64_t delta_size = 0;
		PackedStringArray tags;
		PackedStringArray deps;
	};

private:
	int schema_version = 1;
	String package_name = "default";
	String version = "1.0.0";
	String min_engine_version;
	HashMap<String, BundleInfo> bundles;
	HashMap<String, String> asset_to_bundle;

	void _resolve_deps_dfs(const String &p_name, HashSet<String> &r_visiting, HashSet<String> &r_visited, PackedStringArray &r_order) const;

protected:
	static void _bind_methods();

public:
	static String normalize_asset_path(const String &p_path);

	void clear();

	void set_package_name(const String &p_name) { package_name = p_name; }
	String get_package_name() const { return package_name; }

	void set_version(const String &p_version) { version = p_version; }
	String get_version() const { return version; }

	void set_min_engine_version(const String &p_ver) { min_engine_version = p_ver; }
	String get_min_engine_version() const { return min_engine_version; }

	void add_bundle(const BundleInfo &p_info);
	void map_asset_to_bundle(const String &p_asset_path, const String &p_bundle_name);

	bool has_bundle(const String &p_name) const { return bundles.has(p_name); }
	bool get_bundle_info(const String &p_name, BundleInfo &r_info) const;
	Dictionary get_bundle_dict(const String &p_name) const;
	PackedStringArray get_bundle_names() const;
	const HashMap<String, BundleInfo> &get_bundles_map() const { return bundles; }

	String get_bundle_for_asset(const String &p_asset_path) const;
	PackedStringArray get_bundles_by_tag(const String &p_tag) const;
	PackedStringArray resolve_bundle_dependencies(const PackedStringArray &p_bundles) const;

	Dictionary diff_bundles(const Ref<AssetManifest> &p_old_manifest) const;

	Error parse_from_json(const String &p_json_text);
	String to_json_string() const;
	Error load_from_file(const String &p_path);
	Error save_to_file(const String &p_path) const;
};
