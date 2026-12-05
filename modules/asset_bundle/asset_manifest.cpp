/**************************************************************************/
/*  asset_manifest.cpp                                                    */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             IGODOT ENGINE                              */
/**************************************************************************/

#include "asset_manifest.h"

#include "core/io/file_access.h"
#include "core/io/json.h"
#include "core/object/class_db.h"
#include "core/version.h"

String AssetManifest::normalize_asset_path(const String &p_path) {
	String s = p_path.simplify_path();
	if (!s.begins_with("res://")) {
		s = "res://" + s.trim_prefix("/");
	}
	return s;
}

void AssetManifest::clear() {
	schema_version = 1;
	package_name = "default";
	version = "1.0.0";
	min_engine_version = vformat("%d.%d.%d", GODOT_VERSION_MAJOR, GODOT_VERSION_MINOR, GODOT_VERSION_PATCH);
	bundles.clear();
	asset_to_bundle.clear();
}

void AssetManifest::add_bundle(const BundleInfo &p_info) {
	bundles[p_info.name] = p_info;
}

void AssetManifest::map_asset_to_bundle(const String &p_asset_path, const String &p_bundle_name) {
	asset_to_bundle[normalize_asset_path(p_asset_path)] = p_bundle_name;
}

bool AssetManifest::get_bundle_info(const String &p_name, BundleInfo &r_info) const {
	HashMap<String, BundleInfo>::ConstIterator E = bundles.find(p_name);
	if (!E) {
		return false;
	}
	r_info = E->value;
	return true;
}

Dictionary AssetManifest::get_bundle_dict(const String &p_name) const {
	Dictionary d;
	BundleInfo info;
	if (!get_bundle_info(p_name, info)) {
		return d;
	}
	d["name"] = info.name;
	d["file"] = info.file;
	d["md5"] = info.md5;
	d["size"] = info.size;
	d["delivery"] = info.delivery;
	d["encrypted"] = info.encrypted;
	d["encrypt_directory"] = info.encrypt_directory;
	if (!info.delta_file.is_empty()) {
		d["delta_from_md5"] = info.delta_from_md5;
		d["delta_file"] = info.delta_file;
		d["delta_md5"] = info.delta_md5;
		d["delta_size"] = info.delta_size;
	}
	d["tags"] = info.tags;
	d["deps"] = info.deps;
	return d;
}

PackedStringArray AssetManifest::get_bundle_names() const {
	PackedStringArray names;
	for (const KeyValue<String, BundleInfo> &E : bundles) {
		names.push_back(E.key);
	}
	names.sort();
	return names;
}

String AssetManifest::get_bundle_for_asset(const String &p_asset_path) const {
	String norm = normalize_asset_path(p_asset_path);
	HashMap<String, String>::ConstIterator E = asset_to_bundle.find(norm);
	if (E) {
		return E->value;
	}
	return String();
}

PackedStringArray AssetManifest::get_bundles_by_tag(const String &p_tag) const {
	PackedStringArray matched;
	for (const KeyValue<String, BundleInfo> &E : bundles) {
		if (E.value.tags.has(p_tag)) {
			matched.push_back(E.key);
		}
	}
	matched.sort();
	return matched;
}

void AssetManifest::_resolve_deps_dfs(const String &p_name, HashSet<String> &r_visiting, HashSet<String> &r_visited, PackedStringArray &r_order) const {
	if (r_visited.has(p_name) || r_visiting.has(p_name)) {
		return;
	}
	HashMap<String, BundleInfo>::ConstIterator E = bundles.find(p_name);
	if (!E) {
		return;
	}
	r_visiting.insert(p_name);
	for (int i = 0; i < E->value.deps.size(); i++) {
		_resolve_deps_dfs(E->value.deps[i], r_visiting, r_visited, r_order);
	}
	r_visiting.erase(p_name);
	r_visited.insert(p_name);
	r_order.push_back(p_name);
}

PackedStringArray AssetManifest::resolve_bundle_dependencies(const PackedStringArray &p_bundles) const {
	HashSet<String> visiting;
	HashSet<String> visited;
	PackedStringArray order;
	for (int i = 0; i < p_bundles.size(); i++) {
		_resolve_deps_dfs(p_bundles[i], visiting, visited, order);
	}
	return order;
}

Dictionary AssetManifest::diff_bundles(const Ref<AssetManifest> &p_old_manifest) const {
	PackedStringArray added;
	PackedStringArray updated;
	PackedStringArray delta_eligible;
	PackedStringArray removed;

	for (const KeyValue<String, BundleInfo> &E : bundles) {
		const String &name = E.key;
		const BundleInfo &new_info = E.value;

		BundleInfo old_info;
		if (p_old_manifest.is_null() || !p_old_manifest->get_bundle_info(name, old_info)) {
			added.push_back(name);
		} else if (old_info.md5 != new_info.md5) {
			if (!new_info.delta_file.is_empty() && !new_info.delta_from_md5.is_empty() && new_info.delta_from_md5 == old_info.md5) {
				delta_eligible.push_back(name);
			} else {
				updated.push_back(name);
			}
		}
	}

	if (p_old_manifest.is_valid()) {
		for (const KeyValue<String, BundleInfo> &E : p_old_manifest->bundles) {
			if (!bundles.has(E.key)) {
				removed.push_back(E.key);
			}
		}
	}

	added.sort();
	updated.sort();
	delta_eligible.sort();
	removed.sort();

	Dictionary diff;
	diff["added"] = added;
	diff["updated"] = updated;
	diff["delta_eligible"] = delta_eligible;
	diff["removed"] = removed;
	return diff;
}

Error AssetManifest::parse_from_json(const String &p_json_text) {
	Variant parsed = JSON::parse_string(p_json_text);
	if (parsed.get_type() != Variant::DICTIONARY) {
		return ERR_PARSE_ERROR;
	}

	Dictionary root = parsed;
	clear();

	schema_version = root.get("schema_version", 1);
	package_name = root.get("package_name", "default");
	version = root.get("version", "1.0.0");
	min_engine_version = root.get("min_engine_version", "");

	Variant bundles_var = root.get("bundles", Dictionary());
	if (bundles_var.get_type() == Variant::DICTIONARY) {
		Dictionary bdict = bundles_var;
		Array keys = bdict.keys();
		for (int i = 0; i < keys.size(); i++) {
			String bname = keys[i];
			Dictionary entry = bdict[bname];
			BundleInfo info;
			info.name = bname;
			info.file = entry.get("file", "");
			info.md5 = entry.get("md5", "");
			info.size = (int64_t)entry.get("size", 0);
			info.delivery = entry.get("delivery", "remote_cdn");
			info.encrypted = entry.get("encrypted", false);
			info.encrypt_directory = entry.get("encrypt_directory", false);
			info.delta_from_md5 = entry.get("delta_from_md5", "");
			info.delta_file = entry.get("delta_file", "");
			info.delta_md5 = entry.get("delta_md5", "");
			info.delta_size = (int64_t)entry.get("delta_size", 0);

			Array tags_arr = entry.get("tags", Array());
			for (int j = 0; j < tags_arr.size(); j++) {
				info.tags.push_back(tags_arr[j]);
			}
			Array deps_arr = entry.get("deps", Array());
			for (int j = 0; j < deps_arr.size(); j++) {
				info.deps.push_back(deps_arr[j]);
			}

			bundles[bname] = info;
		}
	}

	Variant map_var = root.get("asset_to_bundle", Dictionary());
	if (map_var.get_type() == Variant::DICTIONARY) {
		Dictionary mdict = map_var;
		Array keys = mdict.keys();
		for (int i = 0; i < keys.size(); i++) {
			String asset_path = keys[i];
			String bname = mdict[asset_path];
			asset_to_bundle[normalize_asset_path(asset_path)] = bname;
		}
	}

	return OK;
}

String AssetManifest::to_json_string() const {
	Dictionary root;
	root["schema_version"] = schema_version;
	root["package_name"] = package_name;
	root["version"] = version;
	root["min_engine_version"] = min_engine_version.is_empty()
			? vformat("%d.%d.%d", GODOT_VERSION_MAJOR, GODOT_VERSION_MINOR, GODOT_VERSION_PATCH)
			: min_engine_version;

	Dictionary bdict;
	PackedStringArray bnames = get_bundle_names();
	for (int i = 0; i < bnames.size(); i++) {
		const BundleInfo &info = bundles[bnames[i]];
		Dictionary entry;
		entry["file"] = info.file;
		entry["md5"] = info.md5;
		entry["size"] = info.size;
		entry["delivery"] = info.delivery;
		entry["encrypted"] = info.encrypted;
		entry["encrypt_directory"] = info.encrypt_directory;
		if (!info.delta_file.is_empty()) {
			entry["delta_from_md5"] = info.delta_from_md5;
			entry["delta_file"] = info.delta_file;
			entry["delta_md5"] = info.delta_md5;
			entry["delta_size"] = info.delta_size;
		}
		Array tags_arr;
		for (int j = 0; j < info.tags.size(); j++) {
			tags_arr.push_back(info.tags[j]);
		}
		entry["tags"] = tags_arr;

		Array deps_arr;
		for (int j = 0; j < info.deps.size(); j++) {
			deps_arr.push_back(info.deps[j]);
		}
		entry["deps"] = deps_arr;

		bdict[bnames[i]] = entry;
	}
	root["bundles"] = bdict;

	Dictionary mdict;
	for (const KeyValue<String, String> &E : asset_to_bundle) {
		mdict[E.key] = E.value;
	}
	root["asset_to_bundle"] = mdict;

	return JSON::stringify(root, "\t", true);
}

Error AssetManifest::load_from_file(const String &p_path) {
	Error err = OK;
	String text = FileAccess::get_file_as_string(p_path, &err);
	if (err != OK) {
		return err;
	}
	return parse_from_json(text);
}

Error AssetManifest::save_to_file(const String &p_path) const {
	Ref<FileAccess> f = FileAccess::open(p_path, FileAccess::WRITE);
	if (f.is_null()) {
		return ERR_CANT_CREATE;
	}
	f->store_string(to_json_string());
	return OK;
}

void AssetManifest::_bind_methods() {
	ClassDB::bind_method(D_METHOD("clear"), &AssetManifest::clear);
	ClassDB::bind_method(D_METHOD("set_package_name", "name"), &AssetManifest::set_package_name);
	ClassDB::bind_method(D_METHOD("get_package_name"), &AssetManifest::get_package_name);
	ClassDB::bind_method(D_METHOD("set_version", "version"), &AssetManifest::set_version);
	ClassDB::bind_method(D_METHOD("get_version"), &AssetManifest::get_version);
	ClassDB::bind_method(D_METHOD("set_min_engine_version", "version"), &AssetManifest::set_min_engine_version);
	ClassDB::bind_method(D_METHOD("get_min_engine_version"), &AssetManifest::get_min_engine_version);
	ClassDB::bind_method(D_METHOD("has_bundle", "name"), &AssetManifest::has_bundle);
	ClassDB::bind_method(D_METHOD("get_bundle_dict", "name"), &AssetManifest::get_bundle_dict);
	ClassDB::bind_method(D_METHOD("get_bundle_names"), &AssetManifest::get_bundle_names);
	ClassDB::bind_method(D_METHOD("get_bundle_for_asset", "asset_path"), &AssetManifest::get_bundle_for_asset);
	ClassDB::bind_method(D_METHOD("get_bundles_by_tag", "tag"), &AssetManifest::get_bundles_by_tag);
	ClassDB::bind_method(D_METHOD("resolve_bundle_dependencies", "bundles"), &AssetManifest::resolve_bundle_dependencies);
	ClassDB::bind_method(D_METHOD("diff_bundles", "old_manifest"), &AssetManifest::diff_bundles);
	ClassDB::bind_method(D_METHOD("parse_from_json", "json_text"), &AssetManifest::parse_from_json);
	ClassDB::bind_method(D_METHOD("to_json_string"), &AssetManifest::to_json_string);
	ClassDB::bind_method(D_METHOD("load_from_file", "path"), &AssetManifest::load_from_file);
	ClassDB::bind_method(D_METHOD("save_to_file", "path"), &AssetManifest::save_to_file);
}
