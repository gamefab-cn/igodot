/**************************************************************************/
/*  test_asset_bundle.cpp                                                 */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             IGODOT ENGINE                              */
/**************************************************************************/

#include "tests/test_macros.h"

TEST_FORCE_LINK(test_asset_bundle)

#include "../asset_bundle_builder.h"
#include "../asset_bundle_config.h"
#include "../asset_manager.h"
#include "../asset_manifest.h"

#include "core/io/dir_access.h"
#include "core/io/file_access.h"
#include "core/io/file_access_pack.h"
#include "tests/test_utils.h"

namespace TestAssetBundle {

TEST_CASE("[AssetManifest] JSON roundtrip, dependency order, and delta diff") {
	Ref<AssetManifest> m1;
	m1.instantiate();
	m1->clear();
	m1->set_package_name("demo");
	m1->set_version("1.0.0");

	AssetManifest::BundleInfo shared;
	shared.name = "shared_ui";
	shared.file = "shared_ui_11111111.pck";
	shared.md5 = "11111111111111111111111111111111";
	shared.size = 1024;
	shared.tags.push_back("preload");
	m1->add_bundle(shared);

	AssetManifest::BundleInfo lv1;
	lv1.name = "level_01";
	lv1.file = "level_01_22222222.pck";
	lv1.md5 = "22222222222222222222222222222222";
	lv1.size = 4096;
	lv1.tags.push_back("chapter1");
	lv1.deps.push_back("shared_ui");
	m1->add_bundle(lv1);
	m1->map_asset_to_bundle("res://levels/lv1/main.tscn", "level_01");

	String json = m1->to_json_string();
	Ref<AssetManifest> m1_loaded;
	m1_loaded.instantiate();
	CHECK(m1_loaded->parse_from_json(json) == OK);
	CHECK(m1_loaded->get_package_name() == "demo");
	CHECK(m1_loaded->get_version() == "1.0.0");
	CHECK(m1_loaded->get_bundle_for_asset("res://levels/lv1/main.tscn") == "level_01");

	PackedStringArray req;
	req.push_back("level_01");
	PackedStringArray order = m1_loaded->resolve_bundle_dependencies(req);
	REQUIRE(order.size() == 2);
	CHECK(order[0] == "shared_ui");
	CHECK(order[1] == "level_01");

	// Build v2 manifest with delta patch from v1's level_01.
	Ref<AssetManifest> m2;
	m2.instantiate();
	m2->clear();
	m2->set_version("1.1.0");
	m2->add_bundle(shared);
	AssetManifest::BundleInfo lv1_v2 = lv1;
	lv1_v2.file = "level_01_33333333.pck";
	lv1_v2.md5 = "33333333333333333333333333333333";
	lv1_v2.delta_from_md5 = lv1.md5;
	lv1_v2.delta_file = "level_01_delta_22222222_to_33333333.pck";
	lv1_v2.delta_md5 = "44444444444444444444444444444444";
	lv1_v2.delta_size = 512;
	m2->add_bundle(lv1_v2);

	Dictionary diff = m2->diff_bundles(m1_loaded);
	PackedStringArray delta_eligible = diff["delta_eligible"];
	REQUIRE(delta_eligible.size() == 1);
	CHECK(delta_eligible[0] == "level_01");
}

TEST_CASE("[AssetBundleBuilder] Encrypted multi-PCK build and PACK_FILE_DELTA patch end-to-end") {
	const String key_hex = "fedcba9876543210fedcba9876543210fedcba9876543210fedcba9876543210";
	const String src_root = TestUtils::get_temp_path("ab_src_root");
	const String out_v1 = TestUtils::get_temp_path("ab_out_v1");
	const String out_v2 = TestUtils::get_temp_path("ab_out_v2");

	DirAccess::make_dir_recursive_absolute(src_root.path_join("chapters/ch1"));

	// Write a reasonably sized payload so delta patch is strictly smaller than full PCK.
	String base_payload;
	for (int i = 0; i < 400; i++) {
		base_payload += vformat("line_%04d: iGodot asset bundle delta compression payload block.\n", i);
	}
	{
		Ref<FileAccess> f = FileAccess::open(src_root.path_join("chapters/ch1/data.txt"), FileAccess::WRITE);
		REQUIRE(f.is_valid());
		f->store_string(base_payload);
	}

	Ref<AssetBundleGroup> group;
	group.instantiate();
	group->set_bundle_name("chapter1");
	group->set_delivery_mode(AssetBundleGroup::DELIVERY_REMOTE_CDN);
	group->set_pack_mode(AssetBundleGroup::PACK_TOGETHER);
	PackedStringArray includes;
	includes.push_back("res://chapters/ch1/**");
	group->set_include_paths(includes);
	PackedStringArray tags;
	tags.push_back("ch1");
	group->set_tags(tags);
	group->set_encrypt_files(true);
	group->set_encrypt_directory(true);

	Ref<AssetBundleConfig> cfg;
	cfg.instantiate();
	cfg->set_package_name("test_pkg");
	cfg->set_version("1.0.0");
	cfg->set_encryption_key(key_hex);
	cfg->set_enable_delta_patches(true);
	TypedArray<AssetBundleGroup> groups;
	groups.push_back(group);
	cfg->set_groups(groups);

	Ref<AssetBundleBuilder> builder;
	builder.instantiate();

	Dictionary rep_v1 = builder->build_from_config(cfg, out_v1, String(), src_root);
	REQUIRE((bool)rep_v1["ok"]);
	CHECK((int)rep_v1["bundles_built"] == 1);

	// Modify a small part of data.txt and build v2 against v1.
	String v2_payload = base_payload + "PATCHED_V2_TAIL_MARKER\n";
	{
		Ref<FileAccess> f = FileAccess::open(src_root.path_join("chapters/ch1/data.txt"), FileAccess::WRITE);
		REQUIRE(f.is_valid());
		f->store_string(v2_payload);
	}

	cfg->set_version("1.1.0");
	Dictionary rep_v2 = builder->build_from_config(cfg, out_v2, out_v1, src_root);
	REQUIRE((bool)rep_v2["ok"]);
	CHECK((int)rep_v2["bundles_built"] == 1);
	CHECK((int)rep_v2["delta_patches_built"] == 1);
	CHECK((int64_t)rep_v2["delta_saved_bytes"] > 0);

	// Verify mounting v1 base + v2 encrypted delta yields exact v2_payload, and unloading reverts cleanly.
	Ref<AssetManifest> m1;
	m1.instantiate();
	REQUIRE(m1->load_from_file(out_v1.path_join("manifest.json")) == OK);
	AssetManifest::BundleInfo b1;
	REQUIRE(m1->get_bundle_info("chapter1", b1));

	Ref<AssetManifest> m2;
	m2.instantiate();
	REQUIRE(m2->load_from_file(out_v2.path_join("manifest.json")) == OK);
	AssetManifest::BundleInfo b2;
	REQUIRE(m2->get_bundle_info("chapter1", b2));
	CHECK(b2.delta_from_md5 == b1.md5);
	CHECK_FALSE(b2.delta_file.is_empty());

	PackedData *pd = PackedData::get_singleton();
	REQUIRE(pd != nullptr);
	Vector<uint8_t> key_bytes = key_hex.hex_decode();

	String v1_pck = out_v1.path_join(b1.file);
	String v2_delta_pck = out_v2.path_join(b2.delta_file);

	CHECK(pd->add_pack(v1_pck, true, 0, key_bytes) == OK);
	CHECK(pd->add_pack(v2_delta_pck, true, 0, key_bytes) == OK);
	{
		Ref<FileAccess> f = pd->try_open_path("res://chapters/ch1/data.txt");
		REQUIRE(f.is_valid());
		CHECK(f->get_as_utf8_string() == v2_payload);
	}

	CHECK(pd->remove_pack(v2_delta_pck) == OK);
	{
		Ref<FileAccess> f = pd->try_open_path("res://chapters/ch1/data.txt");
		REQUIRE(f.is_valid());
		CHECK(f->get_as_utf8_string() == base_payload);
	}

	CHECK(pd->remove_pack(v1_pck) == OK);
	CHECK_FALSE(pd->has_path("res://chapters/ch1/data.txt"));
}

} // namespace TestAssetBundle
