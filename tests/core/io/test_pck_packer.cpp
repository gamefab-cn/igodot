/**************************************************************************/
/*  test_pck_packer.cpp                                                   */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/
/* Copyright (c) 2014-present Godot Engine contributors (see AUTHORS.md). */
/* Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur.                  */
/*                                                                        */
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the        */
/* "Software"), to deal in the Software without restriction, including    */
/* without limitation the rights to use, copy, modify, merge, publish,    */
/* distribute, sublicense, and/or sell copies of the Software, and to     */
/* permit persons to whom the Software is furnished to do so, subject to  */
/* the following conditions:                                              */
/*                                                                        */
/* The above copyright notice and this permission notice shall be         */
/* included in all copies or substantial portions of the Software.        */
/*                                                                        */
/* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,        */
/* EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF     */
/* MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. */
/* IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY   */
/* CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,   */
/* TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE      */
/* SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.                 */
/**************************************************************************/

#include "tests/test_macros.h"

TEST_FORCE_LINK(test_pck_packer)

#include "core/io/file_access.h"
#include "core/io/file_access_pack.h"
#include "core/io/pck_packer.h"
#include "core/os/os.h"
#include "tests/test_utils.h"

namespace TestPCKPacker {

TEST_CASE("[PCKPacker] Pack an empty PCK file") {
	PCKPacker pck_packer;
	const String output_pck_path = TestUtils::get_temp_path("output_empty.pck");
	CHECK_MESSAGE(
			pck_packer.pck_start(output_pck_path) == OK,
			"Starting a PCK file should return an OK error code.");

	CHECK_MESSAGE(
			pck_packer.flush() == OK,
			"Flushing the PCK should return an OK error code.");

	Error err;
	Ref<FileAccess> f = FileAccess::open(output_pck_path, FileAccess::READ, &err);
	CHECK_MESSAGE(
			err == OK,
			"The generated empty PCK file should be opened successfully.");
	CHECK_MESSAGE(
			f->get_length() >= 100,
			"The generated empty PCK file shouldn't be too small (it should have the PCK header).");
	CHECK_MESSAGE(
			f->get_length() <= 500,
			"The generated empty PCK file shouldn't be too large.");
}

TEST_CASE("[PCKPacker] Pack empty with zero alignment invalid") {
	PCKPacker pck_packer;
	const String output_pck_path = TestUtils::get_temp_path("output_empty.pck");
	ERR_PRINT_OFF;
	CHECK_MESSAGE(pck_packer.pck_start(output_pck_path, 0) != OK, "PCK with zero alignment should fail.");
	ERR_PRINT_ON;
}

TEST_CASE("[PCKPacker] Pack empty with invalid key") {
	PCKPacker pck_packer;
	const String output_pck_path = TestUtils::get_temp_path("output_empty.pck");
	ERR_PRINT_OFF;
	CHECK_MESSAGE(pck_packer.pck_start(output_pck_path, 32, "") != OK, "PCK with invalid key should fail.");
	ERR_PRINT_ON;
}

TEST_CASE("[PCKPacker] Pack a PCK file with some files and directories") {
	PCKPacker pck_packer;
	const String output_pck_path = TestUtils::get_temp_path("output_with_files.pck");
	CHECK_MESSAGE(
			pck_packer.pck_start(output_pck_path) == OK,
			"Starting a PCK file should return an OK error code.");

	const String base_dir = OS::get_singleton()->get_executable_path().get_base_dir();

	CHECK_MESSAGE(
			pck_packer.add_file("version.py", base_dir.path_join("../version.py"), "version.py") == OK,
			"Adding a file to the PCK should return an OK error code.");
	CHECK_MESSAGE(
			pck_packer.add_file("some/directories with spaces/to/create/icon.png", base_dir.path_join("../misc/logo/icon.png")) == OK,
			"Adding a file to a new subdirectory in the PCK should return an OK error code.");
	CHECK_MESSAGE(
			pck_packer.add_file("some/directories with spaces/to/create/icon.svg", base_dir.path_join("../misc/logo/icon.svg")) == OK,
			"Adding a file to an existing subdirectory in the PCK should return an OK error code.");
	CHECK_MESSAGE(
			pck_packer.add_file("some/directories with spaces/to/create/icon.png", base_dir.path_join("../misc/logo/logo.png")) == OK,
			"Overriding a non-flushed file to an existing subdirectory in the PCK should return an OK error code.");
	CHECK_MESSAGE(
			pck_packer.add_file_from_buffer("buffer/new.txt", String("Hello world!").to_utf8_buffer()) == OK,
			"Adding a file from a buffer to the PCK in a new subdirectory should return an OK error code.");
	CHECK_MESSAGE(
			pck_packer.flush() == OK,
			"Flushing the PCK should return an OK error code.");

	Error err;
	Ref<FileAccess> f = FileAccess::open(output_pck_path, FileAccess::READ, &err);
	CHECK_MESSAGE(
			err == OK,
			"The generated non-empty PCK file should be opened successfully.");
	CHECK_MESSAGE(
			f->get_length() >= 18000,
			"The generated non-empty PCK file should be large enough to actually hold the contents specified above.");
	CHECK_MESSAGE(
			f->get_length() <= 27000,
			"The generated non-empty PCK file shouldn't be too large.");
}

TEST_CASE("[PackedData] Mount, override, and remove_pack restores shadowed files") {
	const String pack_a = TestUtils::get_temp_path("phase1_pack_a.pck");
	const String pack_b = TestUtils::get_temp_path("phase1_pack_b.pck");

	{
		PCKPacker packer;
		CHECK(packer.pck_start(pack_a) == OK);
		CHECK(packer.add_file_from_buffer("res://phase1/shared.txt", String("from_a").to_utf8_buffer()) == OK);
		CHECK(packer.add_file_from_buffer("res://phase1/only_a.txt", String("only_a").to_utf8_buffer()) == OK);
		CHECK(packer.flush() == OK);
	}
	{
		PCKPacker packer;
		CHECK(packer.pck_start(pack_b) == OK);
		CHECK(packer.add_file_from_buffer("res://phase1/shared.txt", String("from_b").to_utf8_buffer()) == OK);
		CHECK(packer.add_file_from_buffer("res://phase1/sub/only_b.txt", String("only_b").to_utf8_buffer()) == OK);
		CHECK(packer.flush() == OK);
	}

	PackedData *pd = PackedData::get_singleton();
	REQUIRE(pd != nullptr);

	CHECK(pd->add_pack(pack_a, true, 0) == OK);
	CHECK(pd->has_pack(pack_a));
	{
		Ref<FileAccess> f = pd->try_open_path("res://phase1/shared.txt");
		REQUIRE(f.is_valid());
		CHECK(f->get_as_utf8_string() == "from_a");
	}

	CHECK(pd->add_pack(pack_b, true, 0) == OK);
	CHECK(pd->has_pack(pack_b));
	{
		Ref<FileAccess> f = pd->try_open_path("res://phase1/shared.txt");
		REQUIRE(f.is_valid());
		CHECK(f->get_as_utf8_string() == "from_b");
	}
	CHECK(pd->has_path("res://phase1/sub/only_b.txt"));

	// Unload pack_b: shared.txt must revert to pack_a, and only_b.txt + empty dir must be removed.
	CHECK(pd->remove_pack(pack_b) == OK);
	CHECK_FALSE(pd->has_pack(pack_b));
	CHECK_FALSE(pd->has_path("res://phase1/sub/only_b.txt"));
	{
		Ref<FileAccess> f = pd->try_open_path("res://phase1/shared.txt");
		REQUIRE(f.is_valid());
		CHECK(f->get_as_utf8_string() == "from_a");
	}

	// Unload pack_a: everything from pack_a is gone.
	CHECK(pd->remove_pack(pack_a) == OK);
	CHECK_FALSE(pd->has_pack(pack_a));
	CHECK_FALSE(pd->has_path("res://phase1/shared.txt"));
	CHECK_FALSE(pd->has_path("res://phase1/only_a.txt"));
	CHECK(pd->remove_pack(pack_a) == ERR_DOES_NOT_EXIST);
}

TEST_CASE("[PackedData] Encrypted PCK and encrypted PACK_FILE_DELTA patch with unload") {
	const String key_hex = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
	const Vector<uint8_t> key_bytes = key_hex.hex_decode();
	REQUIRE(key_bytes.size() == 32);

	const String base_pack = TestUtils::get_temp_path("phase1_enc_base.pck");
	const String delta_pack = TestUtils::get_temp_path("phase1_enc_delta.pck");

	const Vector<uint8_t> v1_data = String("Hello iGodot v1! This is a base resource payload for delta testing.").to_utf8_buffer();
	const Vector<uint8_t> v2_data = String("Hello iGodot v2! This is a patched resource payload for delta testing.").to_utf8_buffer();

	{
		PCKPacker packer;
		CHECK(packer.pck_start(base_pack, 32, key_hex, true) == OK);
		CHECK(packer.add_file_from_buffer("res://delta_test/data.txt", v1_data, true) == OK);
		CHECK(packer.flush() == OK);
	}
	{
		PCKPacker packer;
		CHECK(packer.pck_start(delta_pack, 32, key_hex, true) == OK);
		CHECK(packer.add_file_delta("res://delta_test/data.txt", v1_data, v2_data, true) == OK);
		CHECK(packer.flush() == OK);
	}

	PackedData *pd = PackedData::get_singleton();
	REQUIRE(pd != nullptr);

	CHECK(pd->add_pack(base_pack, true, 0, key_bytes) == OK);
	{
		Ref<FileAccess> f = pd->try_open_path("res://delta_test/data.txt");
		REQUIRE(f.is_valid());
		CHECK(f->get_as_utf8_string() == "Hello iGodot v1! This is a base resource payload for delta testing.");
	}

	// Mount encrypted delta pack on top.
	CHECK(pd->add_pack(delta_pack, true, 0, key_bytes) == OK);
	CHECK(pd->has_delta_patches("res://delta_test/data.txt"));
	{
		Ref<FileAccess> f = pd->try_open_path("res://delta_test/data.txt");
		REQUIRE(f.is_valid());
		CHECK(f->get_as_utf8_string() == "Hello iGodot v2! This is a patched resource payload for delta testing.");
	}

	// Unload delta pack: must revert back to v1!
	CHECK(pd->remove_pack(delta_pack) == OK);
	CHECK_FALSE(pd->has_delta_patches("res://delta_test/data.txt"));
	{
		Ref<FileAccess> f = pd->try_open_path("res://delta_test/data.txt");
		REQUIRE(f.is_valid());
		CHECK(f->get_as_utf8_string() == "Hello iGodot v1! This is a base resource payload for delta testing.");
	}

	CHECK(pd->remove_pack(base_pack) == OK);
	CHECK_FALSE(pd->has_path("res://delta_test/data.txt"));
}

} // namespace TestPCKPacker
