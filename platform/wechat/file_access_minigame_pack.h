/**************************************************************************/
/*  file_access_minigame_pack.h                                           */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             IGODOT ENGINE                              */
/**************************************************************************/

#pragma once

#if defined(WECHAT_ENABLED) || defined(DOUYIN_ENABLED)

#include "core/io/file_access.h"
#include "core/io/file_access_pack.h"

extern "C" {
extern int godot_mg_pack_open(const char *p_rel_path);
extern double godot_mg_pack_get_size(int p_handle);
extern int godot_mg_pack_read(int p_handle, uint8_t *p_dst, int p_length, double p_position);
extern void godot_mg_pack_close(int p_handle);

extern int godot_mg_bundle_download(const char *p_url, const char *p_rel_path);
extern int godot_mg_bundle_download_poll(int p_task_id, int *r_received, int *r_total);
extern void godot_mg_bundle_download_free(int p_task_id);
extern int godot_mg_bundle_exists(const char *p_rel_path);
extern int godot_mg_bundle_rename(const char *p_from_rel, const char *p_to_rel);
extern int godot_mg_bundle_remove(const char *p_rel_path);
extern double godot_mg_bundle_size(const char *p_rel_path);
}

class FileAccessMiniGamePack : public FileAccess {
	GDSOFTCLASS(FileAccessMiniGamePack, FileAccess);

	int handle = 0;
	String path;
	uint64_t length = 0;
	mutable uint64_t pos = 0;
	mutable bool eof = false;
	mutable Error last_error = OK;

	virtual Error open_internal(const String &p_path, int p_mode_flags) override;
	virtual uint64_t _get_modified_time(const String &p_file) override { return 0; }
	virtual uint64_t _get_access_time(const String &p_file) override { return 0; }
	virtual int64_t _get_size(const String &p_file) override { return -1; }
	virtual BitField<FileAccess::UnixPermissionFlags> _get_unix_permissions(const String &p_file) override { return 0; }
	virtual Error _set_unix_permissions(const String &p_file, BitField<FileAccess::UnixPermissionFlags> p_permissions) override { return FAILED; }
	virtual bool _get_hidden_attribute(const String &p_file) override { return false; }
	virtual Error _set_hidden_attribute(const String &p_file, bool p_hidden) override { return ERR_UNAVAILABLE; }
	virtual bool _get_read_only_attribute(const String &p_file) override { return true; }
	virtual Error _set_read_only_attribute(const String &p_file, bool p_ro) override { return ERR_UNAVAILABLE; }

public:
	virtual bool is_open() const override { return handle > 0; }
	virtual String get_path() const override { return path; }
	virtual String get_path_absolute() const override { return path; }

	virtual void seek(uint64_t p_position) override;
	virtual void seek_end(int64_t p_position = 0) override;
	virtual uint64_t get_position() const override { return pos; }
	virtual uint64_t get_length() const override { return length; }
	virtual bool eof_reached() const override { return eof; }

	virtual uint64_t get_buffer(uint8_t *p_dst, uint64_t p_length) const override;
	virtual Error get_error() const override { return last_error; }

	virtual Error resize(int64_t p_length) override { return ERR_UNAVAILABLE; }
	virtual void flush() override {}
	virtual bool store_buffer(const uint8_t *p_src, uint64_t p_length) override { return false; }
	virtual bool file_exists(const String &p_name) override;
	virtual void close() override;

	static Ref<FileAccess> open_mgpack(const String &p_path, Error *r_error = nullptr);

	virtual ~FileAccessMiniGamePack();
};

class PackedSourceMiniGame : public PackedSourcePCK {
public:
	static constexpr const char *PREFIX = "mgpack://";

	virtual bool try_open_pack(const String &p_path, bool p_replace_files, uint64_t p_offset, const Vector<uint8_t> &p_decryption_key = Vector<uint8_t>()) override;
	virtual Ref<FileAccess> open_pack_file(const String &p_path, Error *r_error = nullptr) override;
};

void register_minigame_pack_source();

#endif // WECHAT_ENABLED || DOUYIN_ENABLED
