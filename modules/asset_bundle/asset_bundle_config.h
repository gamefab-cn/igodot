/**************************************************************************/
/*  asset_bundle_config.h                                                 */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             IGODOT ENGINE                              */
/**************************************************************************/

#pragma once

#include "core/io/resource.h"
#include "core/variant/typed_array.h"

class AssetBundleGroup : public Resource {
	GDCLASS(AssetBundleGroup, Resource);

public:
	enum DeliveryMode {
		DELIVERY_BUILTIN = 0,
		DELIVERY_LOCAL_SUBPACKAGE = 1,
		DELIVERY_REMOTE_CDN = 2,
	};

	enum PackMode {
		PACK_TOGETHER = 0,
		PACK_BY_SUBDIR = 1,
		PACK_BY_FILE = 2,
	};

private:
	String bundle_name;
	DeliveryMode delivery_mode = DELIVERY_REMOTE_CDN;
	PackMode pack_mode = PACK_TOGETHER;
	PackedStringArray tags;
	PackedStringArray include_paths;
	PackedStringArray exclude_paths;
	bool encrypt_files = false;
	bool encrypt_directory = false;

protected:
	static void _bind_methods();

public:
	void set_bundle_name(const String &p_name) { bundle_name = p_name; }
	String get_bundle_name() const { return bundle_name; }

	void set_delivery_mode(DeliveryMode p_mode) { delivery_mode = p_mode; }
	DeliveryMode get_delivery_mode() const { return delivery_mode; }

	void set_pack_mode(PackMode p_mode) { pack_mode = p_mode; }
	PackMode get_pack_mode() const { return pack_mode; }

	void set_tags(const PackedStringArray &p_tags) { tags = p_tags; }
	PackedStringArray get_tags() const { return tags; }

	void set_include_paths(const PackedStringArray &p_paths) { include_paths = p_paths; }
	PackedStringArray get_include_paths() const { return include_paths; }

	void set_exclude_paths(const PackedStringArray &p_paths) { exclude_paths = p_paths; }
	PackedStringArray get_exclude_paths() const { return exclude_paths; }

	void set_encrypt_files(bool p_encrypt) { encrypt_files = p_encrypt; }
	bool is_encrypt_files() const { return encrypt_files; }

	void set_encrypt_directory(bool p_encrypt) { encrypt_directory = p_encrypt; }
	bool is_encrypt_directory() const { return encrypt_directory; }

	static String delivery_mode_to_string(DeliveryMode p_mode);
};

VARIANT_ENUM_CAST(AssetBundleGroup::DeliveryMode);
VARIANT_ENUM_CAST(AssetBundleGroup::PackMode);

class AssetBundleConfig : public Resource {
	GDCLASS(AssetBundleConfig, Resource);

	String package_name = "default";
	String version = "1.0.0";
	String cdn_base_url;
	int shared_bundle_threshold = 2;
	String encryption_key;
	bool enable_delta_patches = true;
	int delta_compression_level = 19;
	TypedArray<AssetBundleGroup> groups;

protected:
	static void _bind_methods();

public:
	void set_package_name(const String &p_name) { package_name = p_name; }
	String get_package_name() const { return package_name; }

	void set_version(const String &p_version) { version = p_version; }
	String get_version() const { return version; }

	void set_cdn_base_url(const String &p_url) { cdn_base_url = p_url; }
	String get_cdn_base_url() const { return cdn_base_url; }

	void set_shared_bundle_threshold(int p_threshold) { shared_bundle_threshold = MAX(2, p_threshold); }
	int get_shared_bundle_threshold() const { return shared_bundle_threshold; }

	void set_encryption_key(const String &p_key) { encryption_key = p_key; }
	String get_encryption_key() const { return encryption_key; }

	void set_enable_delta_patches(bool p_enable) { enable_delta_patches = p_enable; }
	bool is_delta_patches_enabled() const { return enable_delta_patches; }

	void set_delta_compression_level(int p_level) { delta_compression_level = CLAMP(p_level, 1, 22); }
	int get_delta_compression_level() const { return delta_compression_level; }

	void set_groups(const TypedArray<AssetBundleGroup> &p_groups) { groups = p_groups; }
	TypedArray<AssetBundleGroup> get_groups() const { return groups; }
};
