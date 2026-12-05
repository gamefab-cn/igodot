/**************************************************************************/
/*  asset_bundle_builder.h                                                */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             IGODOT ENGINE                              */
/**************************************************************************/

#pragma once

#include "asset_bundle_config.h"
#include "asset_manifest.h"

#include "core/object/ref_counted.h"

class AssetBundleBuilder : public RefCounted {
	GDCLASS(AssetBundleBuilder, RefCounted);

	struct PlannedBundle {
		String name;
		String delivery;
		PackedStringArray tags;
		bool encrypt_files = false;
		bool encrypt_directory = false;
		HashSet<String> entry_files;
		HashSet<String> all_files;
		HashSet<String> deps;
	};

	static void _collect_files_recursive(const String &p_dir, Vector<String> &r_files);
	static bool _matches_any_pattern(const String &p_path, const PackedStringArray &p_patterns);
	static void _expand_dependencies(const String &p_res_path, const String &p_source_root, HashSet<String> &r_out_files, HashSet<String> &r_visited);
	static String _resolve_disk_path(const String &p_res_path, const String &p_source_root);
	static Error _read_pck_entries(const String &p_pck_path, const Vector<uint8_t> &p_key, HashMap<String, Vector<uint8_t>> &r_entries);
	static String _file_md5_hex(const String &p_path);

protected:
	static void _bind_methods();

public:
	// Build all bundles defined in p_config into p_output_dir.
	// If p_previous_build_dir is non-empty and enable_delta_patches is true, generates PACK_FILE_DELTA patch PCKs.
	// If p_source_root is non-empty, maps res:// paths relative to p_source_root (useful for headless builds/tests).
	Dictionary build_from_config(const Ref<AssetBundleConfig> &p_config, const String &p_output_dir, const String &p_previous_build_dir = String(), const String &p_source_root = String());
};
