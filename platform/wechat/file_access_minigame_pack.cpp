/**************************************************************************/
/*  file_access_minigame_pack.cpp                                         */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             IGODOT ENGINE                              */
/**************************************************************************/

#include "file_access_minigame_pack.h"

#if defined(WECHAT_ENABLED) || defined(DOUYIN_ENABLED)

Error FileAccessMiniGamePack::open_internal(const String &p_path, int p_mode_flags) {
	close();

	if (p_mode_flags != FileAccess::READ) {
		last_error = ERR_UNAVAILABLE;
		return last_error;
	}

	CharString utf8 = p_path.utf8();
	handle = godot_mg_pack_open(utf8.get_data());
	if (handle <= 0) {
		handle = 0;
		last_error = ERR_FILE_CANT_OPEN;
		return last_error;
	}

	double sz = godot_mg_pack_get_size(handle);
	if (sz < 0) {
		close();
		last_error = ERR_FILE_CANT_READ;
		return last_error;
	}

	path = p_path;
	length = (uint64_t)sz;
	pos = 0;
	eof = false;
	last_error = OK;
	return OK;
}

void FileAccessMiniGamePack::seek(uint64_t p_position) {
	if (p_position > length) {
		pos = length;
		eof = true;
	} else {
		pos = p_position;
		eof = false;
	}
}

void FileAccessMiniGamePack::seek_end(int64_t p_position) {
	int64_t target = (int64_t)length + p_position;
	if (target < 0) {
		target = 0;
	}
	seek((uint64_t)target);
}

uint64_t FileAccessMiniGamePack::get_buffer(uint8_t *p_dst, uint64_t p_length) const {
	ERR_FAIL_COND_V_MSG(handle <= 0, 0, "File must be opened before use.");
	ERR_FAIL_COND_V(!p_dst && p_length > 0, 0);

	if (eof || p_length == 0) {
		return 0;
	}

	uint64_t remaining = (pos < length) ? (length - pos) : 0;
	uint64_t to_read = p_length;
	if (to_read > remaining) {
		to_read = remaining;
		eof = true;
	}

	if (to_read == 0) {
		last_error = ERR_FILE_EOF;
		return 0;
	}

	// Read in <= 4 MiB chunks to avoid oversized single JS/WASM calls.
	constexpr uint64_t CHUNK_SIZE = 4 * 1024 * 1024;
	uint64_t total_read = 0;
	while (total_read < to_read) {
		uint64_t step = MIN(to_read - total_read, CHUNK_SIZE);
		int got = godot_mg_pack_read(handle, p_dst + total_read, (int)step, (double)(pos + total_read));
		if (got <= 0) {
			eof = true;
			last_error = ERR_FILE_EOF;
			break;
		}
		total_read += (uint64_t)got;
		if ((uint64_t)got < step) {
			eof = true;
			break;
		}
	}

	pos += total_read;
	if (eof) {
		last_error = ERR_FILE_EOF;
	} else {
		last_error = OK;
	}
	return total_read;
}

bool FileAccessMiniGamePack::file_exists(const String &p_name) {
	CharString utf8 = p_name.utf8();
	return godot_mg_bundle_exists(utf8.get_data()) != 0;
}

void FileAccessMiniGamePack::close() {
	if (handle > 0) {
		godot_mg_pack_close(handle);
		handle = 0;
	}
	length = 0;
	pos = 0;
	eof = false;
}

Ref<FileAccess> FileAccessMiniGamePack::open_mgpack(const String &p_path, Error *r_error) {
	Ref<FileAccessMiniGamePack> fa;
	fa.instantiate();
	Error err = fa->open_internal(p_path, FileAccess::READ);
	if (r_error) {
		*r_error = err;
	}
	if (err != OK) {
		return Ref<FileAccess>();
	}
	return fa;
}

FileAccessMiniGamePack::~FileAccessMiniGamePack() {
	close();
}

bool PackedSourceMiniGame::try_open_pack(const String &p_path, bool p_replace_files, uint64_t p_offset, const Vector<uint8_t> &p_decryption_key) {
	if (!p_path.begins_with(PREFIX)) {
		return false;
	}
	return PackedSourcePCK::try_open_pack(p_path, p_replace_files, p_offset, p_decryption_key);
}

Ref<FileAccess> PackedSourceMiniGame::open_pack_file(const String &p_path, Error *r_error) {
	if (!p_path.begins_with(PREFIX)) {
		if (r_error) {
			*r_error = ERR_FILE_UNRECOGNIZED;
		}
		return Ref<FileAccess>();
	}
	return FileAccessMiniGamePack::open_mgpack(p_path, r_error);
}

static bool mg_pack_source_registered = false;

void register_minigame_pack_source() {
	if (mg_pack_source_registered) {
		return;
	}
	if (PackedData::get_singleton() != nullptr) {
		PackedData::get_singleton()->add_pack_source(memnew(PackedSourceMiniGame));
		mg_pack_source_registered = true;
	}
}

#endif // WECHAT_ENABLED || DOUYIN_ENABLED
