/**
 * Douyin Mini Game Display / Window / Virtual Keyboard / Clipboard / TTS JS library.
 * Implements all godot_js_display_* and godot_js_tts_* symbols declared in platform/web/godot_js.h.
 */
const GodotDisplayTT = {
	$GodotDisplayTT__deps: ['$GodotRuntime', '$GodotConfig'],
	$GodotDisplayTT: {
		hidpi: true,
		desired_size: [0, 0],
		window_size: [0, 0],
		vk_cb: null,
		vk_active: false,
		notification_cb: null,
		blur_cb: null,

		getWindowInfo: function () {
			if (typeof tt !== 'undefined' && typeof tt.getWindowInfo === 'function') {
				return tt.getWindowInfo();
			}
			if (typeof tt !== 'undefined' && typeof tt.getSystemInfoSync === 'function') {
				return tt.getSystemInfoSync();
			}
			return { windowWidth: 375, windowHeight: 667, screenWidth: 375, screenHeight: 667, pixelRatio: 1 };
		},

		getPixelRatio: function () {
			if (!GodotDisplayTT.hidpi) {
				return 1;
			}
			const info = GodotDisplayTT.getWindowInfo();
			return info.pixelRatio || 1;
		},

		updateSize: function () {
			const canvas = GodotConfig.canvas;
			if (!canvas) {
				return 0;
			}
			const info = GodotDisplayTT.getWindowInfo();
			const scale = GodotDisplayTT.getPixelRatio();
			const width = Math.max(1, Math.floor((info.windowWidth || 375) * scale));
			const height = Math.max(1, Math.floor((info.windowHeight || 667) * scale));
			if (canvas.width === width && canvas.height === height) {
				return 0;
			}
			canvas.width = width;
			canvas.height = height;
			GodotDisplayTT.window_size = [width, height];
			return 1;
		},

		setupLifecycle: function (cb, p_enter, p_exit, p_in, p_out) {
			GodotDisplayTT.notification_cb = cb;
			if (typeof tt === 'undefined') {
				return;
			}
			if (typeof tt.onShow === 'function') {
				tt.onShow(function () {
					if (GodotDisplayTT.notification_cb) {
						GodotDisplayTT.notification_cb(p_in);
					}
				});
			}
			if (typeof tt.onHide === 'function') {
				tt.onHide(function () {
					if (GodotDisplayTT.notification_cb) {
						GodotDisplayTT.notification_cb(p_out);
					}
					if (GodotDisplayTT.blur_cb) {
						GodotDisplayTT.blur_cb();
					}
				});
			}
		},
	},

	// TTS (not supported in Douyin Mini Game)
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
		return Math.round(GodotDisplayTT.getPixelRatio() * 96);
	},

	godot_js_display_pixel_ratio_get__proxy: 'sync',
	godot_js_display_pixel_ratio_get__sig: 'd',
	godot_js_display_pixel_ratio_get: function () {
		return GodotDisplayTT.getPixelRatio();
	},

	godot_js_display_alert__proxy: 'sync',
	godot_js_display_alert__sig: 'vi',
	godot_js_display_alert: function (p_text) {
		const text = GodotRuntime.parseString(p_text);
		if (typeof tt !== 'undefined' && typeof tt.showModal === 'function') {
			tt.showModal({ title: 'Alert', content: text, showCancel: false });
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
		GodotDisplayTT.hidpi = !!p_hidpi;
		GodotDisplayTT.desired_size = [p_width, p_height];
		GodotDisplayTT.updateSize();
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
		GodotDisplayTT.desired_size = [p_width, p_height];
		GodotDisplayTT.updateSize();
	},

	godot_js_display_size_update__proxy: 'sync',
	godot_js_display_size_update__sig: 'i',
	godot_js_display_size_update: function () {
		return GodotDisplayTT.updateSize();
	},

	godot_js_display_window_size_get__proxy: 'sync',
	godot_js_display_window_size_get__sig: 'vii',
	godot_js_display_window_size_get: function (p_x, p_y) {
		const canvas = GodotConfig.canvas;
		const w = canvas ? canvas.width : GodotDisplayTT.window_size[0];
		const h = canvas ? canvas.height : GodotDisplayTT.window_size[1];
		GodotRuntime.setHeapValue(p_x, w, 'i32');
		GodotRuntime.setHeapValue(p_y, h, 'i32');
	},

	godot_js_display_screen_size_get__proxy: 'sync',
	godot_js_display_screen_size_get__sig: 'vii',
	godot_js_display_screen_size_get: function (p_x, p_y) {
		const info = GodotDisplayTT.getWindowInfo();
		const scale = GodotDisplayTT.getPixelRatio();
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
		if (typeof tt === 'undefined' || typeof tt.setClipboardData !== 'function') {
			return 1;
		}
		tt.setClipboardData({ data: GodotRuntime.parseString(p_text) });
		return 0;
	},

	godot_js_display_clipboard_get__proxy: 'sync',
	godot_js_display_clipboard_get__sig: 'ii',
	godot_js_display_clipboard_get: function (p_callback) {
		if (typeof tt === 'undefined' || typeof tt.getClipboardData !== 'function') {
			return 1;
		}
		const cb = GodotRuntime.get_func(p_callback);
		tt.getClipboardData({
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
		GodotDisplayTT.blur_cb = GodotRuntime.get_func(p_callback);
	},

	godot_js_display_notification_cb__proxy: 'sync',
	godot_js_display_notification_cb__sig: 'viiiii',
	godot_js_display_notification_cb: function (p_callback, p_enter, p_exit, p_in, p_out) {
		const cb = GodotRuntime.get_func(p_callback);
		GodotDisplayTT.setupLifecycle(cb, p_enter, p_exit, p_in, p_out);
	},

	// Virtual keyboard (tt.showKeyboard / tt.onKeyboardInput)
	godot_js_display_vk_available__proxy: 'sync',
	godot_js_display_vk_available__sig: 'i',
	godot_js_display_vk_available: function () {
		return (typeof tt !== 'undefined' && typeof tt.showKeyboard === 'function') ? 1 : 0;
	},

	godot_js_display_vk_cb__proxy: 'sync',
	godot_js_display_vk_cb__sig: 'vi',
	godot_js_display_vk_cb: function (p_input) {
		GodotDisplayTT.vk_cb = GodotRuntime.get_func(p_input);
		if (typeof tt === 'undefined') {
			return;
		}
		if (typeof tt.onKeyboardInput === 'function') {
			tt.onKeyboardInput(function (res) {
				if (GodotDisplayTT.vk_cb) {
					const val = (res && res.value) ? String(res.value) : '';
					const ptr = GodotRuntime.allocString(val);
					GodotDisplayTT.vk_cb(ptr, val.length);
					GodotRuntime.free(ptr);
				}
			});
		}
		if (typeof tt.onKeyboardConfirm === 'function') {
			tt.onKeyboardConfirm(function (res) {
				if (GodotDisplayTT.vk_cb) {
					const val = (res && res.value) ? String(res.value) : '';
					const ptr = GodotRuntime.allocString(val);
					GodotDisplayTT.vk_cb(ptr, val.length);
					GodotRuntime.free(ptr);
				}
				GodotDisplayTT.vk_active = false;
			});
		}
		if (typeof tt.onKeyboardComplete === 'function') {
			tt.onKeyboardComplete(function () {
				GodotDisplayTT.vk_active = false;
			});
		}
	},

	godot_js_display_vk_show__proxy: 'sync',
	godot_js_display_vk_show__sig: 'viiii',
	godot_js_display_vk_show: function (p_text, p_type) {
		if (typeof tt === 'undefined' || typeof tt.showKeyboard !== 'function') {
			return;
		}
		const text = GodotRuntime.parseString(p_text);
		GodotDisplayTT.vk_active = true;
		tt.showKeyboard({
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
		GodotDisplayTT.vk_active = false;
		if (typeof tt !== 'undefined' && typeof tt.hideKeyboard === 'function') {
			tt.hideKeyboard({});
		}
	},
};

autoAddDeps(GodotDisplayTT, '$GodotDisplayTT');
mergeInto(LibraryManager.library, GodotDisplayTT);
