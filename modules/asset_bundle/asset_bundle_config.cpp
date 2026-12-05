/**************************************************************************/
/*  asset_bundle_config.cpp                                               */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             IGODOT ENGINE                              */
/**************************************************************************/

#include "asset_bundle_config.h"

#include "core/object/class_db.h"

String AssetBundleGroup::delivery_mode_to_string(DeliveryMode p_mode) {
	switch (p_mode) {
		case DELIVERY_BUILTIN:
			return "builtin";
		case DELIVERY_LOCAL_SUBPACKAGE:
			return "local_subpackage";
		case DELIVERY_REMOTE_CDN:
		default:
			return "remote_cdn";
	}
}

void AssetBundleGroup::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_bundle_name", "name"), &AssetBundleGroup::set_bundle_name);
	ClassDB::bind_method(D_METHOD("get_bundle_name"), &AssetBundleGroup::get_bundle_name);
	ClassDB::bind_method(D_METHOD("set_delivery_mode", "mode"), &AssetBundleGroup::set_delivery_mode);
	ClassDB::bind_method(D_METHOD("get_delivery_mode"), &AssetBundleGroup::get_delivery_mode);
	ClassDB::bind_method(D_METHOD("set_pack_mode", "mode"), &AssetBundleGroup::set_pack_mode);
	ClassDB::bind_method(D_METHOD("get_pack_mode"), &AssetBundleGroup::get_pack_mode);
	ClassDB::bind_method(D_METHOD("set_tags", "tags"), &AssetBundleGroup::set_tags);
	ClassDB::bind_method(D_METHOD("get_tags"), &AssetBundleGroup::get_tags);
	ClassDB::bind_method(D_METHOD("set_include_paths", "paths"), &AssetBundleGroup::set_include_paths);
	ClassDB::bind_method(D_METHOD("get_include_paths"), &AssetBundleGroup::get_include_paths);
	ClassDB::bind_method(D_METHOD("set_exclude_paths", "paths"), &AssetBundleGroup::set_exclude_paths);
	ClassDB::bind_method(D_METHOD("get_exclude_paths"), &AssetBundleGroup::get_exclude_paths);
	ClassDB::bind_method(D_METHOD("set_encrypt_files", "encrypt"), &AssetBundleGroup::set_encrypt_files);
	ClassDB::bind_method(D_METHOD("is_encrypt_files"), &AssetBundleGroup::is_encrypt_files);
	ClassDB::bind_method(D_METHOD("set_encrypt_directory", "encrypt"), &AssetBundleGroup::set_encrypt_directory);
	ClassDB::bind_method(D_METHOD("is_encrypt_directory"), &AssetBundleGroup::is_encrypt_directory);

	ADD_PROPERTY(PropertyInfo(Variant::STRING, "bundle_name"), "set_bundle_name", "get_bundle_name");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "delivery_mode", PROPERTY_HINT_ENUM, "Builtin,Local Subpackage,Remote CDN"), "set_delivery_mode", "get_delivery_mode");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "pack_mode", PROPERTY_HINT_ENUM, "Pack Together,Pack By Subdir,Pack By File"), "set_pack_mode", "get_pack_mode");
	ADD_PROPERTY(PropertyInfo(Variant::PACKED_STRING_ARRAY, "tags"), "set_tags", "get_tags");
	ADD_PROPERTY(PropertyInfo(Variant::PACKED_STRING_ARRAY, "include_paths"), "set_include_paths", "get_include_paths");
	ADD_PROPERTY(PropertyInfo(Variant::PACKED_STRING_ARRAY, "exclude_paths"), "set_exclude_paths", "get_exclude_paths");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "encrypt_files"), "set_encrypt_files", "is_encrypt_files");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "encrypt_directory"), "set_encrypt_directory", "is_encrypt_directory");

	BIND_ENUM_CONSTANT(DELIVERY_BUILTIN);
	BIND_ENUM_CONSTANT(DELIVERY_LOCAL_SUBPACKAGE);
	BIND_ENUM_CONSTANT(DELIVERY_REMOTE_CDN);

	BIND_ENUM_CONSTANT(PACK_TOGETHER);
	BIND_ENUM_CONSTANT(PACK_BY_SUBDIR);
	BIND_ENUM_CONSTANT(PACK_BY_FILE);
}

void AssetBundleConfig::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_package_name", "name"), &AssetBundleConfig::set_package_name);
	ClassDB::bind_method(D_METHOD("get_package_name"), &AssetBundleConfig::get_package_name);
	ClassDB::bind_method(D_METHOD("set_version", "version"), &AssetBundleConfig::set_version);
	ClassDB::bind_method(D_METHOD("get_version"), &AssetBundleConfig::get_version);
	ClassDB::bind_method(D_METHOD("set_cdn_base_url", "url"), &AssetBundleConfig::set_cdn_base_url);
	ClassDB::bind_method(D_METHOD("get_cdn_base_url"), &AssetBundleConfig::get_cdn_base_url);
	ClassDB::bind_method(D_METHOD("set_shared_bundle_threshold", "threshold"), &AssetBundleConfig::set_shared_bundle_threshold);
	ClassDB::bind_method(D_METHOD("get_shared_bundle_threshold"), &AssetBundleConfig::get_shared_bundle_threshold);
	ClassDB::bind_method(D_METHOD("set_encryption_key", "key"), &AssetBundleConfig::set_encryption_key);
	ClassDB::bind_method(D_METHOD("get_encryption_key"), &AssetBundleConfig::get_encryption_key);
	ClassDB::bind_method(D_METHOD("set_enable_delta_patches", "enable"), &AssetBundleConfig::set_enable_delta_patches);
	ClassDB::bind_method(D_METHOD("is_delta_patches_enabled"), &AssetBundleConfig::is_delta_patches_enabled);
	ClassDB::bind_method(D_METHOD("set_delta_compression_level", "level"), &AssetBundleConfig::set_delta_compression_level);
	ClassDB::bind_method(D_METHOD("get_delta_compression_level"), &AssetBundleConfig::get_delta_compression_level);
	ClassDB::bind_method(D_METHOD("set_groups", "groups"), &AssetBundleConfig::set_groups);
	ClassDB::bind_method(D_METHOD("get_groups"), &AssetBundleConfig::get_groups);

	ADD_PROPERTY(PropertyInfo(Variant::STRING, "package_name"), "set_package_name", "get_package_name");
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "version"), "set_version", "get_version");
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "cdn_base_url"), "set_cdn_base_url", "get_cdn_base_url");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "shared_bundle_threshold", PROPERTY_HINT_RANGE, "2,16,1"), "set_shared_bundle_threshold", "get_shared_bundle_threshold");
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "encryption_key"), "set_encryption_key", "get_encryption_key");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "enable_delta_patches"), "set_enable_delta_patches", "is_delta_patches_enabled");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "delta_compression_level", PROPERTY_HINT_RANGE, "1,22,1"), "set_delta_compression_level", "get_delta_compression_level");
	ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "groups", PROPERTY_HINT_ARRAY_TYPE, vformat("%s/%s:%s", Variant::OBJECT, PROPERTY_HINT_RESOURCE_TYPE, "AssetBundleGroup")), "set_groups", "get_groups");
}
