/**
 * WeChat Mini Game Display / Window / Virtual Keyboard / Clipboard / TTS JS library.
 * Implements all godot_js_display_* and godot_js_tts_* symbols declared in platform/web/godot_js.h.
 */
const GodotDisplayWX = {
	$GodotDisplayWX__deps: ['$GodotRuntime', '$GodotConfig'],
	$GodotDisplayWX: {
		hidpi: true,
		desired_size: [0, 0],
		window_size: [0, 0],
		vk_cb: null,
		vk_active: false,
		notification_cb: null,
		blur_cb: null,

		getWindowInfo: function () {
			if (typeof wx !== 'undefined' && typeof wx.getWindowInfo === 'function') {
				return wx.getWindowInfo();
			}
			if (typeof wx !== 'undefined' && typeof wx.getSystemInfoSync === 'function') {
				return wx.getSystemInfoSync();
			}
			return { windowWidth: 375, windowHeight: 667, screenWidth: 375, screenHeight: 667, pixelRatio: 1 };
		},

		getPixelRatio: function () {
			if (!GodotDisplayWX.hidpi) {
				return 1;
			}
			const info = GodotDisplayWX.getWindowInfo();
			return info.pixelRatio || 1;
		},

		updateSize: function () {
			const canvas = GodotConfig.canvas;
			if (!canvas) {
				return 0;
			}
			const info = GodotDisplayWX.getWindowInfo();
			const scale = GodotDisplayWX.getPixelRatio();
			const width = Math.max(1, Math.floor((info.windowWidth || 375) * scale));
			const height = Math.max(1, Math.floor((info.windowHeight || 667) * scale));
			if (canvas.width === width && canvas.height === height) {
				return 0;
			}
			canvas.width = width;
			canvas.height = height;
			GodotDisplayWX.window_size = [width, height];
			return 1;
		},

		setupLifecycle: function (cb, p_enter, p_exit, p_in, p_out) {
			GodotDisplayWX.notification_cb = cb;
			if (typeof wx === 'undefined') {
				return;
			}
			if (typeof wx.onShow === 'function') {
				wx.onShow(function () {
					if (GodotDisplayWX.notification_cb) {
						GodotDisplayWX.notification_cb(p_in);
					}
				});
			}
			if (typeof wx.onHide === 'function') {
				wx.onHide(function () {
					if (GodotDisplayWX.notification_cb) {
						GodotDisplayWX.notification_cb(p_out);
					}
					if (GodotDisplayWX.blur_cb) {
						GodotDisplayWX.blur_cb();
					}
				});
			}
		},
	},

	// TTS (not supported in WeChat Mini Game)
	godot_js_tts_is_speaking__proxy: 'sync',
	godot_js_tts_is_speaking__sig: 'i',
	godot_js_tts_is_speaking: function () { return 0; },

	godot_js_tts_is_paused__proxy: 'sync',
	godot_js_tts_is_paused__sig: 'i',
	godot_js_tts_is_paused: function () { return 0; },

	godot_js_tts_get_voices__proxy: 'sync',
	godot_js_tts_get_voices__sig: 'ii',
	godot_js_tts_get_voices: function () { return 0; },

	godot_js_tts_speak__proxy: 'sync',
	godot_js_tts_speak__sig: 'viiiffji',
	godot_js_tts_speak: function () {},

	godot_js_tts_pause__proxy: 'sync',
	godot_js_tts_pause__sig: 'v',
	godot_js_tts_pause: function () {},

	godot_js_tts_resume__proxy: 'sync',
	godot_js_tts_resume__sig: 'v',
	godot_js_tts_resume: function () {},

	godot_js_tts_stop__proxy: 'sync',
	godot_js_tts_stop__sig: 'v',
	godot_js_tts_stop: function () {},

	godot_js_display_tts_available__proxy: 'sync',
	godot_js_display_tts_available__sig: 'i',
	godot_js_display_tts_available: function () { return 0; },

	// Display general
	godot_js_display_screen_dpi_get__proxy: 'sync',
	godot_js_display_screen_dpi_get__sig: 'i',
	godot_js_display_screen_dpi_get: function () {
		return Math.round(GodotDisplayWX.getPixelRatio() * 96);
	},

	godot_js_display_pixel_ratio_get__proxy: 'sync',
	godot_js_display_pixel_ratio_get__sig: 'd',
	godot_js_display_pixel_ratio_get: function () {
		return GodotDisplayWX.getPixelRatio();
	},

	godot_js_display_alert__proxy: 'sync',
	godot_js_display_alert__sig: 'vi',
	godot_js_display_alert: function (p_text) {
		const text = GodotRuntime.parseString(p_text);
		if (typeof wx !== 'undefined' && typeof wx.showModal === 'function') {
			wx.showModal({ title: 'Alert', content: text, showCancel: false });
		} else {
			GodotRuntime.print(text);
		}
	},

	godot_js_display_touchscreen_is_available__proxy: 'sync',
	godot_js_display_touchscreen_is_available__sig: 'i',
	godot_js_display_touchscreen_is_available: function () {
		return 1;
	},

	godot_js_display_is_swap_ok_cancel__proxy: 'sync',
	godot_js_display_is_swap_ok_cancel__sig: 'i',
	godot_js_display_is_swap_ok_cancel: function () {
		return 0;
	},

	godot_js_display_setup_canvas__proxy: 'sync',
	godot_js_display_setup_canvas__sig: 'viiii',
	godot_js_display_setup_canvas: function (p_width, p_height, p_fullscreen, p_hidpi) {
		GodotDisplayWX.hidpi = !!p_hidpi;
		GodotDisplayWX.desired_size = [p_width, p_height];
		GodotDisplayWX.updateSize();
	},

	godot_js_display_canvas_focus__proxy: 'sync',
	godot_js_display_canvas_focus__sig: 'v',
	godot_js_display_canvas_focus: function () {},

	godot_js_display_canvas_is_focused__proxy: 'sync',
	godot_js_display_canvas_is_focused__sig: 'i',
	godot_js_display_canvas_is_focused: function () { return 1; },

	godot_js_display_desired_size_set__proxy: 'sync',
	godot_js_display_desired_size_set__sig: 'vii',
	godot_js_display_desired_size_set: function (p_width, p_height) {
		GodotDisplayWX.desired_size = [p_width, p_height];
		GodotDisplayWX.updateSize();
	},

	godot_js_display_size_update__proxy: 'sync',
	godot_js_display_size_update__sig: 'i',
	godot_js_display_size_update: function () {
		return GodotDisplayWX.updateSize();
	},

	godot_js_display_window_size_get__proxy: 'sync',
	godot_js_display_window_size_get__sig: 'vii',
	godot_js_display_window_size_get: function (p_x, p_y) {
		const canvas = GodotConfig.canvas;
		const w = canvas ? canvas.width : GodotDisplayWX.window_size[0];
		const h = canvas ? canvas.height : GodotDisplayWX.window_size[1];
		GodotRuntime.setHeapValue(p_x, w, 'i32');
		GodotRuntime.setHeapValue(p_y, h, 'i32');
	},

	godot_js_display_screen_size_get__proxy: 'sync',
	godot_js_display_screen_size_get__sig: 'vii',
	godot_js_display_screen_size_get: function (p_x, p_y) {
		const info = GodotDisplayWX.getWindowInfo();
		const scale = GodotDisplayWX.getPixelRatio();
		GodotRuntime.setHeapValue(p_x, Math.floor((info.screenWidth || info.windowWidth || 375) * scale), 'i32');
		GodotRuntime.setHeapValue(p_y, Math.floor((info.screenHeight || info.windowHeight || 667) * scale), 'i32');
	},

	godot_js_display_fullscreen_request__proxy: 'sync',
	godot_js_display_fullscreen_request__sig: 'i',
	godot_js_display_fullscreen_request: function () { return 0; },

	godot_js_display_fullscreen_exit__proxy: 'sync',
	godot_js_display_fullscreen_exit__sig: 'i',
	godot_js_display_fullscreen_exit: function () { return 0; },

	godot_js_display_window_title_set__proxy: 'sync',
	godot_js_display_window_title_set__sig: 'vi',
	godot_js_display_window_title_set: function () {},

	godot_js_display_window_icon_set__proxy: 'sync',
	godot_js_display_window_icon_set__sig: 'vii',
	godot_js_display_window_icon_set: function () {},

	godot_js_display_has_webgl__proxy: 'sync',
	godot_js_display_has_webgl__sig: 'ii',
	godot_js_display_has_webgl: function (p_version) {
		if (p_version !== 1 && p_version !== 2) {
			return 0;
		}
		const canvas = GodotConfig.canvas;
		if (!canvas || typeof canvas.getContext !== 'function') {
			return 0;
		}
		try {
			const ctx = canvas.getContext(p_version === 2 ? 'webgl2' : 'webgl', { antialias: false });
			return ctx ? 1 : 0;
		} catch (e) {
			return 0;
		}
	},

	// Clipboard
	godot_js_display_clipboard_set__proxy: 'sync',
	godot_js_display_clipboard_set__sig: 'ii',
	godot_js_display_clipboard_set: function (p_text) {
		if (typeof wx === 'undefined' || typeof wx.setClipboardData !== 'function') {
			return 1;
		}
		wx.setClipboardData({ data: GodotRuntime.parseString(p_text) });
		return 0;
	},

	godot_js_display_clipboard_get__proxy: 'sync',
	godot_js_display_clipboard_get__sig: 'ii',
	godot_js_display_clipboard_get: function (p_callback) {
		if (typeof wx === 'undefined' || typeof wx.getClipboardData !== 'function') {
			return 1;
		}
		const cb = GodotRuntime.get_func(p_callback);
		wx.getClipboardData({
			success: function (res) {
				const ptr = GodotRuntime.allocString(res.data || '');
				cb(ptr);
				GodotRuntime.free(ptr);
			},
		});
		return 0;
	},

	// Cursor (no-op on mobile mini game)
	godot_js_display_cursor_set_shape__proxy: 'sync',
	godot_js_display_cursor_set_shape__sig: 'vi',
	godot_js_display_cursor_set_shape: function () {},

	godot_js_display_cursor_is_hidden__proxy: 'sync',
	godot_js_display_cursor_is_hidden__sig: 'i',
	godot_js_display_cursor_is_hidden: function () { return 0; },

	godot_js_display_cursor_set_custom_shape__proxy: 'sync',
	godot_js_display_cursor_set_custom_shape__sig: 'viiiii',
	godot_js_display_cursor_set_custom_shape: function () {},

	godot_js_display_cursor_set_visible__proxy: 'sync',
	godot_js_display_cursor_set_visible__sig: 'vi',
	godot_js_display_cursor_set_visible: function () {},

	godot_js_display_cursor_lock_set__proxy: 'sync',
	godot_js_display_cursor_lock_set__sig: 'vi',
	godot_js_display_cursor_lock_set: function () {},

	godot_js_display_cursor_is_locked__proxy: 'sync',
	godot_js_display_cursor_is_locked__sig: 'i',
	godot_js_display_cursor_is_locked: function () { return 0; },

	// Listeners
	godot_js_display_fullscreen_cb__proxy: 'sync',
	godot_js_display_fullscreen_cb__sig: 'vi',
	godot_js_display_fullscreen_cb: function () {},

	godot_js_display_window_blur_cb__proxy: 'sync',
	godot_js_display_window_blur_cb__sig: 'vi',
	godot_js_display_window_blur_cb: function (p_callback) {
		GodotDisplayWX.blur_cb = GodotRuntime.get_func(p_callback);
	},

	godot_js_display_notification_cb__proxy: 'sync',
	godot_js_display_notification_cb__sig: 'viiiii',
	godot_js_display_notification_cb: function (p_callback, p_enter, p_exit, p_in, p_out) {
		const cb = GodotRuntime.get_func(p_callback);
		GodotDisplayWX.setupLifecycle(cb, p_enter, p_exit, p_in, p_out);
	},

	// Virtual keyboard (wx.showKeyboard / wx.onKeyboardInput)
	godot_js_display_vk_available__proxy: 'sync',
	godot_js_display_vk_available__sig: 'i',
	godot_js_display_vk_available: function () {
		return (typeof wx !== 'undefined' && typeof wx.showKeyboard === 'function') ? 1 : 0;
	},

	godot_js_display_vk_cb__proxy: 'sync',
	godot_js_display_vk_cb__sig: 'vi',
	godot_js_display_vk_cb: function (p_input) {
		GodotDisplayWX.vk_cb = GodotRuntime.get_func(p_input);
		if (typeof wx === 'undefined') {
			return;
		}
		if (typeof wx.onKeyboardInput === 'function') {
			wx.onKeyboardInput(function (res) {
				if (GodotDisplayWX.vk_cb) {
					const val = (res && res.value) ? String(res.value) : '';
					const ptr = GodotRuntime.allocString(val);
					GodotDisplayWX.vk_cb(ptr, val.length);
					GodotRuntime.free(ptr);
				}
			});
		}
		if (typeof wx.onKeyboardConfirm === 'function') {
			wx.onKeyboardConfirm(function (res) {
				if (GodotDisplayWX.vk_cb) {
					const val = (res && res.value) ? String(res.value) : '';
					const ptr = GodotRuntime.allocString(val);
					GodotDisplayWX.vk_cb(ptr, val.length);
					GodotRuntime.free(ptr);
				}
				GodotDisplayWX.vk_active = false;
			});
		}
		if (typeof wx.onKeyboardComplete === 'function') {
			wx.onKeyboardComplete(function () {
				GodotDisplayWX.vk_active = false;
			});
		}
	},

	godot_js_display_vk_show__proxy: 'sync',
	godot_js_display_vk_show__sig: 'viiii',
	godot_js_display_vk_show: function (p_text, p_type) {
		if (typeof wx === 'undefined' || typeof wx.showKeyboard !== 'function') {
			return;
		}
		const text = GodotRuntime.parseString(p_text);
		GodotDisplayWX.vk_active = true;
		wx.showKeyboard({
			defaultValue: text || '',
			maxLength: 1024,
			multiple: p_type === 1, // KEYBOARD_TYPE_MULTILINE
			confirmHold: false,
			confirmType: 'done',
		});
	},

	godot_js_display_vk_hide__proxy: 'sync',
	godot_js_display_vk_hide__sig: 'v',
	godot_js_display_vk_hide: function () {
		GodotDisplayWX.vk_active = false;
		if (typeof wx !== 'undefined' && typeof wx.hideKeyboard === 'function') {
			wx.hideKeyboard({});
		}
	},
};

autoAddDeps(GodotDisplayWX, '$GodotDisplayWX');
mergeInto(LibraryManager.library, GodotDisplayWX);
