/**
 * Douyin Mini Game zero-MEMFS-copy pack reader and bundle downloader.
 * Stores downloaded .pck bundles under `${tt.env.USER_DATA_PATH}/godot_bundles/`
 * (outside TTFS/MEMFS) and reads slices on demand via FileSystemManager.
 */
const GodotMiniGamePack = {
	$GodotMiniGamePack__deps: ['$IDHandler', '$GodotRuntime'],
	$GodotMiniGamePack: {
		_getBundlesRoot: function () {
			if (typeof tt !== 'undefined' && tt.env && tt.env.USER_DATA_PATH) {
				return `${tt.env.USER_DATA_PATH}/godot_bundles`;
			}
			return null;
		},

		_ensureDirSync: function (fs, dirPath) {
			try {
				fs.accessSync(dirPath);
			} catch (e) {
				try {
					fs.mkdirSync(dirPath, true);
				} catch (err) { /* ignore */ }
			}
		},

		_resolvePath: function (relPath) {
			const root = GodotMiniGamePack._getBundlesRoot();
			if (!root) {
				return null;
			}
			let clean = relPath || '';
			if (clean.startsWith('mgpack://')) {
				clean = clean.slice('mgpack://'.length);
			}
			while (clean.startsWith('/')) {
				clean = clean.slice(1);
			}
			return `${root}/${clean}`;
		},

		_ensureParentDirSync: function (fs, fullPath) {
			const idx = fullPath.lastIndexOf('/');
			if (idx > 0) {
				GodotMiniGamePack._ensureDirSync(fs, fullPath.slice(0, idx));
			}
		},
	},

	godot_mg_pack_open__proxy: 'sync',
	godot_mg_pack_open__sig: 'ii',
	godot_mg_pack_open: function (p_rel_path) {
		if (typeof tt === 'undefined' || typeof tt.getFileSystemManager !== 'function') {
			return 0;
		}
		const relPath = GodotRuntime.parseString(p_rel_path);
		const filePath = GodotMiniGamePack._resolvePath(relPath);
		if (!filePath) {
			return 0;
		}
		const fs = tt.getFileSystemManager();
		let size = 0;
		try {
			const stat = fs.statSync(filePath);
			size = stat ? (stat.size || 0) : 0;
		} catch (e) {
			return 0;
		}

		let fd = null;
		if (typeof fs.openSync === 'function' && typeof fs.readSync === 'function') {
			try {
				fd = fs.openSync({ filePath: filePath, flag: 'r' });
			} catch (e) {
				fd = null;
			}
		}

		return IDHandler.add({
			filePath: filePath,
			size: size,
			fd: fd,
		});
	},

	godot_mg_pack_get_size__proxy: 'sync',
	godot_mg_pack_get_size__sig: 'di',
	godot_mg_pack_get_size: function (p_handle) {
		const obj = IDHandler.get(p_handle);
		return obj ? obj.size : -1;
	},

	godot_mg_pack_read__proxy: 'sync',
	godot_mg_pack_read__sig: 'iiiid',
	godot_mg_pack_read: function (p_handle, p_dst, p_length, p_position) {
		const obj = IDHandler.get(p_handle);
		if (!obj || p_length <= 0) {
			return 0;
		}
		const fs = tt.getFileSystemManager();
		if (obj.fd !== null && typeof fs.readSync === 'function') {
			try {
				const res = fs.readSync({
					fd: obj.fd,
					arrayBuffer: HEAPU8.buffer,
					offset: p_dst,
					length: p_length,
					position: p_position,
				});
				if (res && typeof res.bytesRead === 'number') {
					return res.bytesRead;
				}
				return typeof res === 'number' ? res : p_length;
			} catch (e) {
				// Fall through to readFileSync slice fallback.
			}
		}

		try {
			const data = fs.readFileSync(obj.filePath, undefined, p_position, p_length);
			const bytes = data instanceof ArrayBuffer ? new Uint8Array(data) : new Uint8Array(data.buffer || data);
			const toCopy = Math.min(p_length, bytes.byteLength);
			HEAPU8.set(bytes.subarray(0, toCopy), p_dst);
			return toCopy;
		} catch (e) {
			return 0;
		}
	},

	godot_mg_pack_close__proxy: 'sync',
	godot_mg_pack_close__sig: 'vi',
	godot_mg_pack_close: function (p_handle) {
		const obj = IDHandler.get(p_handle);
		if (!obj) {
			return;
		}
		IDHandler.remove(p_handle);
		if (obj.fd !== null && typeof tt !== 'undefined' && typeof tt.getFileSystemManager === 'function') {
			try {
				const fs = tt.getFileSystemManager();
				if (typeof fs.closeSync === 'function') {
					fs.closeSync({ fd: obj.fd });
				}
			} catch (e) { /* ignore */ }
		}
	},

	godot_mg_bundle_download__proxy: 'sync',
	godot_mg_bundle_download__sig: 'iii',
	godot_mg_bundle_download: function (p_url, p_rel_path) {
		const obj = {
			task: null,
			state: 0, // 0: in_progress, 1: done, -1: error
			received: 0,
			total: 0,
		};
		const id = IDHandler.add(obj);
		if (typeof tt === 'undefined' || typeof tt.downloadFile !== 'function' || typeof tt.getFileSystemManager !== 'function') {
			obj.state = -1;
			return id;
		}

		const url = GodotRuntime.parseString(p_url);
		const relPath = GodotRuntime.parseString(p_rel_path);
		const filePath = GodotMiniGamePack._resolvePath(relPath);
		if (!filePath) {
			obj.state = -1;
			return id;
		}

		const fs = tt.getFileSystemManager();
		GodotMiniGamePack._ensureParentDirSync(fs, filePath);

		const task = tt.downloadFile({
			url: url,
			filePath: filePath,
			success: function (res) {
				const target = IDHandler.get(id);
				if (!target) {
					return;
				}
				if (res && res.statusCode >= 200 && res.statusCode < 300) {
					target.state = 1;
				} else {
					try {
						fs.unlinkSync(filePath);
					} catch (e) { /* ignore */ }
					target.state = -1;
				}
			},
			fail: function () {
				const target = IDHandler.get(id);
				if (!target) {
					return;
				}
				try {
					fs.unlinkSync(filePath);
				} catch (e) { /* ignore */ }
				target.state = -1;
			},
		});

		obj.task = task;
		if (task && typeof task.onProgressUpdate === 'function') {
			task.onProgressUpdate(function (res) {
				const target = IDHandler.get(id);
				if (!target) {
					return;
				}
				target.received = res.totalBytesWritten || 0;
				target.total = res.totalBytesExpectedToWrite || 0;
			});
		}

		return id;
	},

	godot_mg_bundle_download_poll__proxy: 'sync',
	godot_mg_bundle_download_poll__sig: 'iiii',
	godot_mg_bundle_download_poll: function (p_task_id, p_received_ptr, p_total_ptr) {
		const obj = IDHandler.get(p_task_id);
		if (!obj) {
			return -1;
		}
		if (p_received_ptr) {
			setValue(p_received_ptr, obj.received, 'i32');
		}
		if (p_total_ptr) {
			setValue(p_total_ptr, obj.total, 'i32');
		}
		return obj.state;
	},

	godot_mg_bundle_download_free__proxy: 'sync',
	godot_mg_bundle_download_free__sig: 'vi',
	godot_mg_bundle_download_free: function (p_task_id) {
		const obj = IDHandler.get(p_task_id);
		if (!obj) {
			return;
		}
		IDHandler.remove(p_task_id);
		if (obj.state === 0 && obj.task && typeof obj.task.abort === 'function') {
			try {
				obj.task.abort();
			} catch (e) { /* ignore */ }
		}
	},

	godot_mg_bundle_exists__proxy: 'sync',
	godot_mg_bundle_exists__sig: 'ii',
	godot_mg_bundle_exists: function (p_rel_path) {
		if (typeof tt === 'undefined' || typeof tt.getFileSystemManager !== 'function') {
			return 0;
		}
		const filePath = GodotMiniGamePack._resolvePath(GodotRuntime.parseString(p_rel_path));
		if (!filePath) {
			return 0;
		}
		try {
			tt.getFileSystemManager().accessSync(filePath);
			return 1;
		} catch (e) {
			return 0;
		}
	},

	godot_mg_bundle_rename__proxy: 'sync',
	godot_mg_bundle_rename__sig: 'iii',
	godot_mg_bundle_rename: function (p_from_rel, p_to_rel) {
		if (typeof tt === 'undefined' || typeof tt.getFileSystemManager !== 'function') {
			return 0;
		}
		const fromPath = GodotMiniGamePack._resolvePath(GodotRuntime.parseString(p_from_rel));
		const toPath = GodotMiniGamePack._resolvePath(GodotRuntime.parseString(p_to_rel));
		if (!fromPath || !toPath) {
			return 0;
		}
		const fs = tt.getFileSystemManager();
		GodotMiniGamePack._ensureParentDirSync(fs, toPath);
		try {
			try {
				fs.unlinkSync(toPath);
			} catch (e) { /* ignore */ }
			fs.renameSync(fromPath, toPath);
			return 1;
		} catch (e) {
			return 0;
		}
	},

	godot_mg_bundle_remove__proxy: 'sync',
	godot_mg_bundle_remove__sig: 'ii',
	godot_mg_bundle_remove: function (p_rel_path) {
		if (typeof tt === 'undefined' || typeof tt.getFileSystemManager !== 'function') {
			return 0;
		}
		const filePath = GodotMiniGamePack._resolvePath(GodotRuntime.parseString(p_rel_path));
		if (!filePath) {
			return 0;
		}
		try {
			tt.getFileSystemManager().unlinkSync(filePath);
			return 1;
		} catch (e) {
			return 0;
		}
	},

	godot_mg_bundle_size__proxy: 'sync',
	godot_mg_bundle_size__sig: 'di',
	godot_mg_bundle_size: function (p_rel_path) {
		if (typeof tt === 'undefined' || typeof tt.getFileSystemManager !== 'function') {
			return -1;
		}
		const filePath = GodotMiniGamePack._resolvePath(GodotRuntime.parseString(p_rel_path));
		if (!filePath) {
			return -1;
		}
		try {
			const st = tt.getFileSystemManager().statSync(filePath);
			return st ? (st.size || 0) : -1;
		} catch (e) {
			return -1;
		}
	},
};

autoAddDeps(GodotMiniGamePack, '$GodotMiniGamePack');
mergeInto(LibraryManager.library, GodotMiniGamePack);
