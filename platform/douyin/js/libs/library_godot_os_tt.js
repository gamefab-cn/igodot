/**
 * Douyin Mini Game IDHandler, GodotConfig, GodotFS (TTFS-backed), GodotOS, and PWA stubs.
 */
const IDHandler = {
	$IDHandler: {
		_last_id: 0,
		_references: {},

		get: function (p_id) {
			return IDHandler._references[p_id];
		},

		add: function (p_data) {
			const id = ++IDHandler._last_id;
			IDHandler._references[id] = p_data;
			return id;
		},

		remove: function (p_id) {
			delete IDHandler._references[p_id];
		},
	},
};

autoAddDeps(IDHandler, '$IDHandler');
mergeInto(LibraryManager.library, IDHandler);

const GodotConfig = {
	$GodotConfig__postset: 'Module["initConfig"] = GodotConfig.init_config;',
	$GodotConfig__deps: ['$GodotRuntime'],
	$GodotConfig: {
		canvas: null,
		locale: 'zh_CN',
		canvas_resize_policy: 2,
		virtual_keyboard: true,
		persistent_drops: false,
		debug_port: null,
		on_execute: null,
		on_terminate_pid: null,
		on_exit: null,
		godot_pool_size: 1,
		pid: 0,

		init_config: function (p_opts) {
			GodotConfig.canvas_resize_policy = p_opts['canvasResizePolicy'];
			GodotConfig.canvas = p_opts['canvas'];
			GodotConfig.locale = p_opts['locale'] || 'zh_CN';
			GodotConfig.virtual_keyboard = p_opts['virtualKeyboard'];
			GodotConfig.persistent_drops = !!p_opts['persistentDrops'];
			GodotConfig.debug_port = p_opts['debugPort'] || null;
			GodotConfig.on_execute = p_opts['onExecute'];
			GodotConfig.on_terminate_pid = p_opts['onTerminatePID'];
			GodotConfig.on_exit = p_opts['onExit'];
			GodotConfig.godot_pool_size = 1;
			GodotConfig.pid = p_opts['pid'] || 0;
			if (p_opts['focusCanvas'] && GodotConfig.canvas && typeof GodotConfig.canvas.focus === 'function') {
				GodotConfig.canvas.focus();
			}
		},

		locate_file: function (file) {
			return Module['locateFile'](file);
		},

		clear: function () {
			GodotConfig.canvas = null;
			GodotConfig.locale = 'zh_CN';
			GodotConfig.canvas_resize_policy = 2;
			GodotConfig.virtual_keyboard = true;
			GodotConfig.persistent_drops = false;
			GodotConfig.debug_port = null;
			GodotConfig.on_execute = null;
			GodotConfig.on_terminate_pid = null;
			GodotConfig.on_exit = null;
		},
	},

	godot_js_config_pid_get__proxy: 'sync',
	godot_js_config_pid_get__sig: 'i',
	godot_js_config_pid_get: function () {
		return GodotConfig.pid;
	},

	godot_js_config_canvas_id_get__proxy: 'sync',
	godot_js_config_canvas_id_get__sig: 'vii',
	godot_js_config_canvas_id_get: function (p_ptr, p_ptr_max) {
		GodotRuntime.stringToHeap(`#${GodotConfig.canvas ? GodotConfig.canvas.id : 'canvas'}`, p_ptr, p_ptr_max);
	},

	godot_js_config_locale_get__proxy: 'sync',
	godot_js_config_locale_get__sig: 'vii',
	godot_js_config_locale_get: function (p_ptr, p_ptr_max) {
		GodotRuntime.stringToHeap(GodotConfig.locale, p_ptr, p_ptr_max);
	},
};

autoAddDeps(GodotConfig, '$GodotConfig');
mergeInto(LibraryManager.library, GodotConfig);

const GodotFS = {
	$GodotFS__deps: ['$FS', '$TTFS', '$GodotRuntime'],
	$GodotFS__postset: [
		'Module["initFS"] = GodotFS.init;',
		'Module["deinitFS"] = GodotFS.deinit;',
		'Module["copyToFS"] = GodotFS.copy_to_fs;',
	].join(''),
	$GodotFS: {
		ENOENT: 44,
		_ttfs: false,
		_syncing: false,
		_mount_points: [],

		is_persistent: function () {
			return GodotFS._ttfs ? 1 : 0;
		},

		init: function (persistentPaths) {
			GodotFS._ttfs = false;
			if (!Array.isArray(persistentPaths)) {
				return Promise.reject(new Error('Persistent paths must be an array'));
			}
			if (!persistentPaths.length) {
				return Promise.resolve();
			}
			GodotFS._mount_points = persistentPaths.slice();

			function createRecursive(dir) {
				try {
					FS.stat(dir);
				} catch (e) {
					if (e.errno !== GodotFS.ENOENT) {
						GodotRuntime.error(e);
					}
					FS.mkdirTree(dir);
				}
			}

			GodotFS._mount_points.forEach(function (path) {
				createRecursive(path);
				FS.mount(TTFS, {}, path);
			});

			return new Promise(function (resolve) {
				FS.syncfs(true, function (err) {
					if (err) {
						GodotFS._ttfs = false;
						GodotRuntime.print(`TTFS unavailable, using volatile MEMFS: ${err}`);
					} else {
						GodotFS._ttfs = true;
					}
					resolve(err);
				});
			});
		},

		deinit: function () {
			GodotFS._mount_points.forEach(function (path) {
				try {
					FS.unmount(path);
				} catch (e) {
					GodotRuntime.print('Already unmounted', e);
				}
			});
			GodotFS._mount_points = [];
			GodotFS._ttfs = false;
			GodotFS._syncing = false;
		},

		sync: function () {
			if (GodotFS._syncing) {
				return Promise.resolve();
			}
			GodotFS._syncing = true;
			return new Promise(function (resolve) {
				FS.syncfs(false, function (error) {
					if (error) {
						GodotRuntime.error(`Failed to save TTFS state: ${error.message || error}`);
					}
					GodotFS._syncing = false;
					resolve(error);
				});
			});
		},

		copy_to_fs: function (path, buffer) {
			const idx = path.lastIndexOf('/');
			let dir = '/';
			if (idx > 0) {
				dir = path.slice(0, idx);
			}
			try {
				FS.stat(dir);
			} catch (e) {
				if (e.errno !== GodotFS.ENOENT) {
					GodotRuntime.error(e);
				}
				FS.mkdirTree(dir);
			}
			FS.writeFile(path, new Uint8Array(buffer));
		},
	},
};

mergeInto(LibraryManager.library, GodotFS);

const GodotOS = {
	$GodotOS__deps: ['$GodotRuntime', '$GodotConfig', '$GodotFS'],
	$GodotOS__postset: [
		'Module["request_quit"] = function() { GodotOS.request_quit() };',
		'Module["force_quit"] = function(code) { _emscripten_force_exit(code ?? 1) };',
		'Module["onExit"] = GodotOS.cleanup;',
		'GodotOS._fs_sync_promise = Promise.resolve();',
	].join(''),
	$GodotOS: {
		request_quit: function () {},
		_async_cbs: [],
		_fs_sync_promise: null,

		atexit: function (p_promise_cb) {
			GodotOS._async_cbs.push(p_promise_cb);
		},

		cleanup: function (exit_code) {
			const cb = GodotConfig.on_exit;
			GodotFS.deinit();
			GodotConfig.clear();
			if (cb) {
				cb(exit_code);
			}
		},

		finish_async: function (callback) {
			GodotOS._fs_sync_promise.then(function () {
				const promises = [];
				GodotOS._async_cbs.forEach(function (cb) {
					promises.push(new Promise(cb));
				});
				return Promise.all(promises);
			}).then(function () {
				return GodotFS.sync();
			}).then(function () {
				setTimeout(function () {
					callback();
				}, 0);
			});
		},
	},

	godot_js_os_finish_async__proxy: 'sync',
	godot_js_os_finish_async__sig: 'vi',
	godot_js_os_finish_async: function (p_callback) {
		const func = GodotRuntime.get_func(p_callback);
		GodotOS.finish_async(func);
	},

	godot_js_os_request_quit_cb__proxy: 'sync',
	godot_js_os_request_quit_cb__sig: 'vi',
	godot_js_os_request_quit_cb: function (p_callback) {
		GodotOS.request_quit = GodotRuntime.get_func(p_callback);
	},

	godot_js_os_fs_is_persistent__proxy: 'sync',
	godot_js_os_fs_is_persistent__sig: 'i',
	godot_js_os_fs_is_persistent: function () {
		return GodotFS.is_persistent();
	},

	godot_js_os_fs_sync__proxy: 'sync',
	godot_js_os_fs_sync__sig: 'vi',
	godot_js_os_fs_sync: function (callback) {
		const func = GodotRuntime.get_func(callback);
		GodotOS._fs_sync_promise = GodotFS.sync();
		GodotOS._fs_sync_promise.then(function () {
			func();
		});
	},

	godot_js_os_has_feature__proxy: 'sync',
	godot_js_os_has_feature__sig: 'ii',
	godot_js_os_has_feature: function (p_ftr) {
		const ftr = GodotRuntime.parseString(p_ftr);
		if (ftr === 'douyin' || ftr === 'douyin_minigame' || ftr === 'web' || ftr === 'mobile') {
			return 1;
		}
		if (typeof tt !== 'undefined') {
			let info = null;
			if (typeof tt.getDeviceInfo === 'function') {
				info = tt.getDeviceInfo();
			} else if (typeof tt.getSystemInfoSync === 'function') {
				info = tt.getSystemInfoSync();
			}
			if (info && info.platform) {
				const platform = String(info.platform).toLowerCase();
				if (ftr === 'web_android' && platform === 'android') {
					return 1;
				}
				if (ftr === 'web_ios' && platform === 'ios') {
					return 1;
				}
				if (ftr === 'web_windows' && platform === 'windows') {
					return 1;
				}
				if (ftr === 'web_macos' && (platform === 'mac' || platform === 'macos')) {
					return 1;
				}
			}
		}
		return 0;
	},

	godot_js_os_execute__proxy: 'sync',
	godot_js_os_execute__sig: 'ipp',
	godot_js_os_execute: function () {
		return 0;
	},

	godot_js_os_kill__proxy: 'sync',
	godot_js_os_kill__sig: 'ii',
	godot_js_os_kill: function () {
		return 0;
	},

	godot_js_os_shell_open__proxy: 'sync',
	godot_js_os_shell_open__sig: 'vi',
	godot_js_os_shell_open: function (p_uri) {
		const uri = GodotRuntime.parseString(p_uri);
		if (typeof tt !== 'undefined' && typeof tt.setClipboardData === 'function') {
			tt.setClipboardData({ data: uri });
		}
	},

	godot_js_os_hw_concurrency_get__proxy: 'sync',
	godot_js_os_hw_concurrency_get__sig: 'i',
	godot_js_os_hw_concurrency_get: function () {
		return 1;
	},

	godot_js_os_thread_pool_size_get__proxy: 'sync',
	godot_js_os_thread_pool_size_get__sig: 'i',
	godot_js_os_thread_pool_size_get: function () {
		return 1;
	},

	godot_js_os_download_buffer__proxy: 'sync',
	godot_js_os_download_buffer__sig: 'viiii',
	godot_js_os_download_buffer: function () {
		// Not supported in Douyin Mini Game sandbox.
	},

	godot_js_pwa_cb__proxy: 'sync',
	godot_js_pwa_cb__sig: 'vi',
	godot_js_pwa_cb: function () {
		// PWA is not used in Douyin Mini Game.
	},

	godot_js_pwa_update__proxy: 'sync',
	godot_js_pwa_update__sig: 'i',
	godot_js_pwa_update: function () {
		return 1;
	},
};

autoAddDeps(GodotOS, '$GodotOS');
mergeInto(LibraryManager.library, GodotOS);
