/**************************************************************************/
/*  asset_bundle_builder.cpp                                              */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             IGODOT ENGINE                              */
/**************************************************************************/

#include "asset_bundle_builder.h"

#include "core/crypto/crypto_core.h"
#include "core/io/config_file.h"
#include "core/io/delta_encoding.h"
#include "core/io/dir_access.h"
#include "core/io/file_access.h"
#include "core/io/file_access_encrypted.h"
#include "core/io/file_access_pack.h"
#include "core/io/json.h"
#include "core/io/pck_packer.h"
#include "core/io/resource_loader.h"
#include "core/object/class_db.h"
#include "core/version.h"

void AssetBundleBuilder::_collect_files_recursive(const String &p_dir, Vector<String> &r_files) {
	Ref<DirAccess> da = DirAccess::open(p_dir);
	if (da.is_null()) {
		return;
	}
	da->list_dir_begin();
	String name = da->get_next();
	while (!name.is_empty()) {
		if (name == "." || name == ".." || name == ".git" || name == ".godot") {
			name = da->get_next();
			continue;
		}
		String full = p_dir.path_join(name);
		if (da->current_is_dir()) {
			_collect_files_recursive(full, r_files);
		} else if (!name.ends_with(".import") && !name.ends_with(".uid")) {
			r_files.push_back(full);
		}
		name = da->get_next();
	}
	da->list_dir_end();
}

bool AssetBundleBuilder::_matches_any_pattern(const String &p_path, const PackedStringArray &p_patterns) {
	for (int i = 0; i < p_patterns.size(); i++) {
		String pat = p_patterns[i];
		if (pat.is_empty()) {
			continue;
		}
		if (p_path == pat || p_path.match(pat)) {
			return true;
		}
		// Treat directory prefix patterns cleanly.
		String dir_prefix = pat.ends_with("/") ? pat : (pat + "/");
		if (p_path.begins_with(dir_prefix)) {
			return true;
		}
	}
	return false;
}

String AssetBundleBuilder::_resolve_disk_path(const String &p_res_path, const String &p_source_root) {
	if (p_source_root.is_empty()) {
		return p_res_path;
	}
	String rel = p_res_path.simplify_path().trim_prefix("res://").trim_prefix("/");
	return p_source_root.path_join(rel);
}

void AssetBundleBuilder::_expand_dependencies(const String &p_res_path, const String &p_source_root, HashSet<String> &r_out_files, HashSet<String> &r_visited) {
	String norm = AssetManifest::normalize_asset_path(p_res_path);
	if (r_visited.has(norm)) {
		return;
	}
	r_visited.insert(norm);

	String disk_path = _resolve_disk_path(norm, p_source_root);
	if (!FileAccess::exists(disk_path)) {
		return;
	}
	r_out_files.insert(norm);

	// Include companion .import file and imported binary artifacts in .godot/imported/.
	String import_res = norm + ".import";
	String import_disk = disk_path + ".import";
	if (FileAccess::exists(import_disk)) {
		r_out_files.insert(import_res);
		Ref<ConfigFile> cf;
		cf.instantiate();
		if (cf->load(import_disk) == OK && cf->has_section("deps")) {
			if (cf->has_section_key("deps", "dest_files")) {
				PackedStringArray dests = cf->get_value("deps", "dest_files");
				for (int i = 0; i < dests.size(); i++) {
					String d_norm = AssetManifest::normalize_asset_path(dests[i]);
					if (FileAccess::exists(_resolve_disk_path(d_norm, p_source_root))) {
						r_out_files.insert(d_norm);
					}
				}
			}
			if (cf->has_section_key("deps", "path")) {
				String p_val = cf->get_value("deps", "path");
				String p_norm = AssetManifest::normalize_asset_path(p_val);
				if (FileAccess::exists(_resolve_disk_path(p_norm, p_source_root))) {
					r_out_files.insert(p_norm);
				}
			}
		}
	}

	// Include companion .uid file if present.
	String uid_res = norm + ".uid";
	if (FileAccess::exists(disk_path + ".uid")) {
		r_out_files.insert(uid_res);
	}

	// Recursively resolve Godot resource dependencies when building from project res://.
	if (p_source_root.is_empty()) {
		List<String> deps;
		ResourceLoader::get_dependencies(norm, &deps, false);
		for (const String &dep : deps) {
			String dep_path = dep.get_slice("::", 0);
			if (dep_path.begins_with("uid://")) {
				dep_path = ResourceUID::uid_to_path(dep_path);
			}
			if (dep_path.begins_with("res://")) {
				_expand_dependencies(dep_path, p_source_root, r_out_files, r_visited);
			}
		}
	}
}

Error AssetBundleBuilder::_read_pck_entries(const String &p_pck_path, const Vector<uint8_t> &p_key, HashMap<String, Vector<uint8_t>> &r_entries) {
	r_entries.clear();
	Ref<FileAccess> f = FileAccess::open(p_pck_path, FileAccess::READ);
	if (f.is_null()) {
		return ERR_FILE_CANT_OPEN;
	}

	uint32_t magic = f->get_32();
	if (magic != PACK_HEADER_MAGIC) {
		return ERR_FILE_UNRECOGNIZED;
	}

	uint32_t version = f->get_32();
	f->get_32(); // major
	f->get_32(); // minor
	f->get_32(); // patch
	uint32_t pack_flags = f->get_32();
	bool enc_dir = (pack_flags & PACK_DIR_ENCRYPTED) != 0;
	uint64_t file_base = f->get_64();
	uint64_t dir_offset = 0;

	if (version == PACK_FORMAT_VERSION_V3 || version == PACK_FORMAT_VERSION_V4) {
		dir_offset = f->get_64();
		f->seek(dir_offset);
	} else if (version == PACK_FORMAT_VERSION_V2) {
		for (int i = 0; i < 16; i++) {
			f->get_32();
		}
	} else {
		return ERR_FILE_UNRECOGNIZED;
	}

	int file_count = f->get_32();
	Ref<FileAccess> dir_f = f;
	Ref<FileAccessEncrypted> fae_dir;
	if (enc_dir) {
		ERR_FAIL_COND_V_MSG(p_key.size() != 32, ERR_INVALID_PARAMETER, "256-bit key required to read encrypted PCK directory.");
		fae_dir.instantiate();
		Error err = fae_dir->open_and_parse(f, p_key, FileAccessEncrypted::MODE_READ, false);
		if (err != OK) {
			return err;
		}
		dir_f = fae_dir;
	}

	struct DirItem {
		String path;
		uint64_t ofs = 0;
		uint64_t size = 0;
		uint32_t flags = 0;
	};
	Vector<DirItem> items;
	items.resize(file_count);
	for (int i = 0; i < file_count; i++) {
		uint32_t sl = dir_f->get_32();
		CharString cs;
		cs.resize_uninitialized(sl + 1);
		dir_f->get_buffer((uint8_t *)cs.ptr(), sl);
		cs[sl] = 0;

		DirItem it;
		it.path = AssetManifest::normalize_asset_path(String::utf8(cs.ptr()));
		it.ofs = file_base + dir_f->get_64();
		it.size = dir_f->get_64();
		uint8_t md5_dummy[16];
		dir_f->get_buffer(md5_dummy, 16);
		it.flags = dir_f->get_32();
		items.write[i] = it;
	}
	fae_dir.unref();

	for (int i = 0; i < items.size(); i++) {
		const DirItem &it = items[i];
		if ((it.flags & PACK_FILE_REMOVAL) || (it.flags & PACK_FILE_DELTA)) {
			continue;
		}
		f->seek(it.ofs);
		Vector<uint8_t> data;
		if (it.flags & PACK_FILE_ENCRYPTED) {
			ERR_FAIL_COND_V_MSG(p_key.size() != 32, ERR_INVALID_PARAMETER, "256-bit key required to read encrypted PCK entry.");
			Ref<FileAccessEncrypted> fae;
			fae.instantiate();
			Error err = fae->open_and_parse(f, p_key, FileAccessEncrypted::MODE_READ, false);
			if (err != OK) {
				return err;
			}
			data.resize(it.size);
			if (it.size > 0) {
				fae->get_buffer(data.ptrw(), it.size);
			}
		} else {
			data = f->get_buffer(it.size);
		}
		r_entries[it.path] = data;
	}

	return OK;
}

String AssetBundleBuilder::_file_md5_hex(const String &p_path) {
	return FileAccess::get_md5(p_path);
}

Dictionary AssetBundleBuilder::build_from_config(const Ref<AssetBundleConfig> &p_config, const String &p_output_dir, const String &p_previous_build_dir, const String &p_source_root) {
	Dictionary report;
	report["ok"] = false;
	report["bundles_built"] = 0;
	report["delta_patches_built"] = 0;
	report["total_bytes"] = (int64_t)0;
	report["delta_saved_bytes"] = (int64_t)0;

	if (p_config.is_null()) {
		report["error"] = "AssetBundleConfig is null.";
		return report;
	}

	String enc_key_hex = p_config->get_encryption_key().strip_edges().to_lower();
	Vector<uint8_t> enc_key_bytes;
	if (!enc_key_hex.is_empty()) {
		if (!enc_key_hex.is_valid_hex_number(false) || enc_key_hex.length() != 64) {
			report["error"] = "Invalid encryption_key (must be empty or 64 hex chars).";
			return report;
		}
		enc_key_bytes = enc_key_hex.hex_decode();
	} else {
		enc_key_hex = "0000000000000000000000000000000000000000000000000000000000000000";
	}

	Error dir_err = DirAccess::make_dir_recursive_absolute(p_output_dir);
	if (dir_err != OK) {
		report["error"] = vformat("Failed to create output directory: %s", p_output_dir);
		return report;
	}

	// Load previous manifest if provided for delta patch generation.
	Ref<AssetManifest> prev_manifest;
	if (!p_previous_build_dir.is_empty() && p_config->is_delta_patches_enabled()) {
		String prev_manifest_path = p_previous_build_dir.path_join("manifest.json");
		if (FileAccess::exists(prev_manifest_path)) {
			prev_manifest.instantiate();
			if (prev_manifest->load_from_file(prev_manifest_path) != OK) {
				prev_manifest.unref();
			}
		}
	}

	// Step 1: Plan bundles from groups.
	HashMap<String, PlannedBundle> planned;
	TypedArray<AssetBundleGroup> groups = p_config->get_groups();
	String scan_root = p_source_root.is_empty() ? String("res://") : p_source_root;

	Vector<String> all_project_files;
	_collect_files_recursive(scan_root, all_project_files);

	// Normalize scanned files to res:// paths.
	Vector<String> all_res_files;
	all_res_files.resize(all_project_files.size());
	for (int i = 0; i < all_project_files.size(); i++) {
		String f = all_project_files[i];
		if (!p_source_root.is_empty()) {
			String rel = f.trim_prefix(p_source_root).trim_prefix("/");
			f = "res://" + rel;
		}
		all_res_files.write[i] = AssetManifest::normalize_asset_path(f);
	}

	for (int g = 0; g < groups.size(); g++) {
		Ref<AssetBundleGroup> group = groups[g];
		if (group.is_null() || group->get_bundle_name().is_empty()) {
			continue;
		}

		PackedStringArray includes = group->get_include_paths();
		PackedStringArray excludes = group->get_exclude_paths();
		String delivery_str = AssetBundleGroup::delivery_mode_to_string(group->get_delivery_mode());

		for (int f_idx = 0; f_idx < all_res_files.size(); f_idx++) {
			const String &res_path = all_res_files[f_idx];
			if (!_matches_any_pattern(res_path, includes)) {
				continue;
			}
			if (!excludes.is_empty() && _matches_any_pattern(res_path, excludes)) {
				continue;
			}

			String target_bundle_name = group->get_bundle_name();
			if (group->get_pack_mode() == AssetBundleGroup::PACK_BY_SUBDIR) {
				String dir_name = res_path.get_base_dir().get_file();
				if (!dir_name.is_empty()) {
					target_bundle_name = group->get_bundle_name() + "_" + dir_name;
				}
			} else if (group->get_pack_mode() == AssetBundleGroup::PACK_BY_FILE) {
				String file_stem = res_path.get_file().get_basename();
				target_bundle_name = group->get_bundle_name() + "_" + file_stem;
			}

			if (!planned.has(target_bundle_name)) {
				PlannedBundle pb;
				pb.name = target_bundle_name;
				pb.delivery = delivery_str;
				pb.tags = group->get_tags();
				pb.encrypt_files = group->is_encrypt_files();
				pb.encrypt_directory = group->is_encrypt_directory();
				planned[target_bundle_name] = pb;
			}
			planned[target_bundle_name].entry_files.insert(res_path);
		}
	}

	// Step 2: Expand dependencies for every planned bundle.
	HashMap<String, HashSet<String>> file_owners;
	for (KeyValue<String, PlannedBundle> &E : planned) {
		HashSet<String> visited;
		for (const String &entry : E.value.entry_files) {
			_expand_dependencies(entry, p_source_root, E.value.all_files, visited);
		}
		for (const String &f : E.value.all_files) {
			file_owners[f].insert(E.key);
		}
	}

	// Step 3: Extract shared dependencies (>= threshold) into shared_deps bundle to eliminate redundancy.
	const int threshold = p_config->get_shared_bundle_threshold();
	HashSet<String> shared_files;
	HashSet<String> shared_consumers;
	for (const KeyValue<String, HashSet<String>> &E : file_owners) {
		if ((int)E.value.size() < threshold) {
			continue;
		}
		// Never steal explicit entry files or files owned by a builtin bundle.
		bool keep_in_place = false;
		for (const String &bname : E.value) {
			const PlannedBundle &pb = planned[bname];
			if (pb.delivery == "builtin" || pb.entry_files.has(E.key)) {
				keep_in_place = true;
				break;
			}
		}
		if (!keep_in_place) {
			shared_files.insert(E.key);
			for (const String &bname : E.value) {
				shared_consumers.insert(bname);
			}
		}
	}

	if (!shared_files.is_empty()) {
		PlannedBundle shared_pb;
		shared_pb.name = "shared_deps";
		shared_pb.delivery = "remote_cdn";
		shared_pb.tags.push_back("preload");
		shared_pb.encrypt_files = !p_config->get_encryption_key().is_empty();
		shared_pb.encrypt_directory = !p_config->get_encryption_key().is_empty();
		shared_pb.all_files = shared_files;
		planned["shared_deps"] = shared_pb;

		for (const String &bname : shared_consumers) {
			for (const String &sf : shared_files) {
				planned[bname].all_files.erase(sf);
			}
			planned[bname].deps.insert("shared_deps");
		}
	}

	// Step 4: Pack each bundle (and generate PACK_FILE_DELTA patches against previous build if enabled).
	Ref<AssetManifest> manifest;
	manifest.instantiate();
	manifest->clear();
	manifest->set_package_name(p_config->get_package_name());
	manifest->set_version(p_config->get_version());

	int bundles_built = 0;
	int delta_patches_built = 0;
	int64_t total_bytes = 0;
	int64_t delta_saved_bytes = 0;

	for (const KeyValue<String, PlannedBundle> &E : planned) {
		const PlannedBundle &pb = E.value;
		if (pb.all_files.is_empty()) {
			continue;
		}

		// Collect sorted file list for deterministic PCK output.
		Vector<String> sorted_files;
		for (const String &f : pb.all_files) {
			sorted_files.push_back(f);
		}
		sorted_files.sort();

		String tmp_pck = p_output_dir.path_join(pb.name + ".tmp.pck");
		Ref<PCKPacker> packer;
		packer.instantiate();
		bool use_enc = (pb.encrypt_files || pb.encrypt_directory) && !enc_key_bytes.is_empty();
		Error perr = packer->pck_start(tmp_pck, 32, enc_key_hex, use_enc && pb.encrypt_directory);
		if (perr != OK) {
			report["error"] = vformat("PCKPacker::pck_start failed for bundle '%s'.", pb.name);
			return report;
		}

		HashMap<String, Vector<uint8_t>> new_file_bytes;
		for (int i = 0; i < sorted_files.size(); i++) {
			const String &res_path = sorted_files[i];
			String disk_path = _resolve_disk_path(res_path, p_source_root);
			Vector<uint8_t> bytes = FileAccess::get_file_as_bytes(disk_path);
			perr = packer->add_file_from_buffer(res_path, bytes, use_enc && pb.encrypt_files);
			if (perr != OK) {
				report["error"] = vformat("Failed to pack '%s' into bundle '%s'.", res_path, pb.name);
				return report;
			}
			new_file_bytes[res_path] = bytes;
		}
		perr = packer->flush(false);
		if (perr != OK) {
			report["error"] = vformat("PCKPacker::flush failed for bundle '%s'.", pb.name);
			return report;
		}

		String md5 = _file_md5_hex(tmp_pck);
		String final_file = vformat("%s_%s.pck", pb.name, md5.substr(0, 8));
		String final_path = p_output_dir.path_join(final_file);
		if (FileAccess::exists(final_path)) {
			DirAccess::remove_absolute(final_path);
		}
		DirAccess::rename_absolute(tmp_pck, final_path);

		Ref<FileAccess> fa_size = FileAccess::open(final_path, FileAccess::READ);
		int64_t full_size = fa_size.is_valid() ? (int64_t)fa_size->get_length() : 0;
		fa_size.unref();

		AssetManifest::BundleInfo binfo;
		binfo.name = pb.name;
		binfo.file = final_file;
		binfo.md5 = md5;
		binfo.size = full_size;
		binfo.delivery = pb.delivery;
		binfo.encrypted = use_enc && pb.encrypt_files;
		binfo.encrypt_directory = use_enc && pb.encrypt_directory;
		binfo.tags = pb.tags;
		for (const String &dep : pb.deps) {
			binfo.deps.push_back(dep);
		}

		// Optional file-level PACK_FILE_DELTA patch generation against previous build.
		AssetManifest::BundleInfo prev_binfo;
		if (prev_manifest.is_valid() && prev_manifest->get_bundle_info(pb.name, prev_binfo) && prev_binfo.md5 != md5) {
			String prev_pck_path = p_previous_build_dir.path_join(prev_binfo.file);
			HashMap<String, Vector<uint8_t>> old_file_bytes;
			if (FileAccess::exists(prev_pck_path) && _read_pck_entries(prev_pck_path, enc_key_bytes, old_file_bytes) == OK) {
				String tmp_delta = p_output_dir.path_join(pb.name + ".delta.tmp.pck");
				Ref<PCKPacker> dpacker;
				dpacker.instantiate();
				if (dpacker->pck_start(tmp_delta, 32, enc_key_hex, binfo.encrypt_directory) == OK) {
					bool delta_ok = true;
					// Modified & added files.
					for (int i = 0; i < sorted_files.size(); i++) {
						const String &res_path = sorted_files[i];
						const Vector<uint8_t> &new_bytes = new_file_bytes[res_path];
						HashMap<String, Vector<uint8_t>>::ConstIterator OldIt = old_file_bytes.find(res_path);
						if (OldIt) {
							if (OldIt->value == new_bytes) {
								continue; // Unchanged file: omit from delta patch.
							}
							if (dpacker->add_file_delta(res_path, OldIt->value, new_bytes, binfo.encrypted, p_config->get_delta_compression_level()) != OK) {
								delta_ok = false;
								break;
							}
						} else {
							if (dpacker->add_file_from_buffer(res_path, new_bytes, binfo.encrypted) != OK) {
								delta_ok = false;
								break;
							}
						}
					}
					// Removed files.
					if (delta_ok) {
						for (const KeyValue<String, Vector<uint8_t>> &OldE : old_file_bytes) {
							if (!new_file_bytes.has(OldE.key)) {
								dpacker->add_file_removal(OldE.key);
							}
						}
					}

					if (delta_ok && dpacker->flush(false) == OK) {
						Ref<FileAccess> df = FileAccess::open(tmp_delta, FileAccess::READ);
						int64_t dsize = df.is_valid() ? (int64_t)df->get_length() : 0;
						df.unref();
						if (dsize > 0 && dsize < full_size) {
							String dmd5 = _file_md5_hex(tmp_delta);
							String dfile = vformat("%s_delta_%s_to_%s.pck", pb.name, prev_binfo.md5.substr(0, 8), md5.substr(0, 8));
							String dpath = p_output_dir.path_join(dfile);
							if (FileAccess::exists(dpath)) {
								DirAccess::remove_absolute(dpath);
							}
							DirAccess::rename_absolute(tmp_delta, dpath);

							binfo.delta_from_md5 = prev_binfo.md5;
							binfo.delta_file = dfile;
							binfo.delta_md5 = dmd5;
							binfo.delta_size = dsize;
							delta_patches_built++;
							delta_saved_bytes += (full_size - dsize);
						} else {
							DirAccess::remove_absolute(tmp_delta);
						}
					} else {
						DirAccess::remove_absolute(tmp_delta);
					}
				}
			}
		}

		manifest->add_bundle(binfo);
		for (int i = 0; i < sorted_files.size(); i++) {
			manifest->map_asset_to_bundle(sorted_files[i], pb.name);
		}

		bundles_built++;
		total_bytes += full_size;
	}

	// Write manifest.json, versioned manifest, and version.json.
	String manifest_path = p_output_dir.path_join("manifest.json");
	Error merr = manifest->save_to_file(manifest_path);
	if (merr != OK) {
		report["error"] = "Failed to save manifest.json.";
		return report;
	}
	manifest->save_to_file(p_output_dir.path_join(vformat("manifest_%s.json", p_config->get_version())));

	Dictionary ver_obj;
	ver_obj["package_name"] = p_config->get_package_name();
	ver_obj["version"] = p_config->get_version();
	ver_obj["manifest_file"] = "manifest.json";
	ver_obj["manifest_md5"] = _file_md5_hex(manifest_path);
	Ref<FileAccess> vf = FileAccess::open(p_output_dir.path_join("version.json"), FileAccess::WRITE);
	if (vf.is_valid()) {
		vf->store_string(JSON::stringify(ver_obj, "\t", true));
	}

	report["ok"] = true;
	report["manifest_path"] = manifest_path;
	report["bundles_built"] = bundles_built;
	report["delta_patches_built"] = delta_patches_built;
	report["total_bytes"] = total_bytes;
	report["delta_saved_bytes"] = delta_saved_bytes;
	return report;
}

void AssetBundleBuilder::_bind_methods() {
	ClassDB::bind_method(D_METHOD("build_from_config", "config", "output_dir", "previous_build_dir", "source_root"), &AssetBundleBuilder::build_from_config, DEFVAL(String()), DEFVAL(String()));
}
