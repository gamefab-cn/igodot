/**
 * Douyin Mini Game Input JS library.
 * Bridges tt.onTouchStart/Move/End/Cancel and tt.vibrateShort/Long to Godot's C++ input callbacks.
 */
const GodotInputTT = {
	$GodotInputTT__deps: ['$GodotRuntime', '$GodotConfig', '$GodotDisplayTT'],
	$GodotInputTT: {
		ime_active: false,

		dispatchTouch: function (type, cb, ids_ptr, coords_ptr, evt) {
			const touches = (evt && evt.changedTouches) ? evt.changedTouches : [];
			const count = Math.min(touches.length, 32);
			if (count === 0) {
				return;
			}
			const scale = GodotDisplayTT.getPixelRatio();
			for (let i = 0; i < count; i++) {
				const t = touches[i];
				GodotRuntime.setHeapValue(ids_ptr + i * 4, t.identifier || 0, 'i32');
				GodotRuntime.setHeapValue(coords_ptr + (i * 2) * 8, (t.clientX || 0) * scale, 'double');
				GodotRuntime.setHeapValue(coords_ptr + (i * 2 + 1) * 8, (t.clientY || 0) * scale, 'double');
			}
			cb(type, count);
		},
	},

	godot_js_input_mouse_button_cb__proxy: 'sync',
	godot_js_input_mouse_button_cb__sig: 'vi',
	godot_js_input_mouse_button_cb: function () {},

	godot_js_input_mouse_move_cb__proxy: 'sync',
	godot_js_input_mouse_move_cb__sig: 'vi',
	godot_js_input_mouse_move_cb: function () {},

	godot_js_input_mouse_wheel_cb__proxy: 'sync',
	godot_js_input_mouse_wheel_cb__sig: 'vi',
	godot_js_input_mouse_wheel_cb: function () {},

	godot_js_input_touch_cb__proxy: 'sync',
	godot_js_input_touch_cb__sig: 'viii',
	godot_js_input_touch_cb: function (p_callback, r_identifiers, r_coords) {
		const cb = GodotRuntime.get_func(p_callback);
		if (typeof tt === 'undefined') {
			return;
		}
		// Match display_server_web.cpp touch event types: 0=start, 1=move, 2=end, 3=cancel.
		if (typeof tt.onTouchStart === 'function') {
			tt.onTouchStart(function (evt) {
				GodotInputTT.dispatchTouch(0, cb, r_identifiers, r_coords, evt);
			});
		}
		if (typeof tt.onTouchMove === 'function') {
			tt.onTouchMove(function (evt) {
				GodotInputTT.dispatchTouch(1, cb, r_identifiers, r_coords, evt);
			});
		}
		if (typeof tt.onTouchEnd === 'function') {
			tt.onTouchEnd(function (evt) {
				GodotInputTT.dispatchTouch(2, cb, r_identifiers, r_coords, evt);
			});
		}
		if (typeof tt.onTouchCancel === 'function') {
			tt.onTouchCancel(function (evt) {
				GodotInputTT.dispatchTouch(3, cb, r_identifiers, r_coords, evt);
			});
		}
	},

	godot_js_input_key_cb__proxy: 'sync',
	godot_js_input_key_cb__sig: 'viii',
	godot_js_input_key_cb: function () {},

	godot_js_input_vibrate_handheld__proxy: 'sync',
	godot_js_input_vibrate_handheld__sig: 'vi',
	godot_js_input_vibrate_handheld: function (p_duration_ms) {
		if (typeof tt === 'undefined') {
			return;
		}
		if (p_duration_ms <= 50 && typeof tt.vibrateShort === 'function') {
			tt.vibrateShort({});
		} else if (typeof tt.vibrateLong === 'function') {
			tt.vibrateLong({});
		}
	},

	godot_js_set_ime_active__proxy: 'sync',
	godot_js_set_ime_active__sig: 'vi',
	godot_js_set_ime_active: function (p_active) {
		GodotInputTT.ime_active = !!p_active;
	},

	godot_js_set_ime_position__proxy: 'sync',
	godot_js_set_ime_position__sig: 'vii',
	godot_js_set_ime_position: function () {},

	godot_js_set_ime_cb__proxy: 'sync',
	godot_js_set_ime_cb__sig: 'viiii',
	godot_js_set_ime_cb: function () {},

	godot_js_is_ime_focused__proxy: 'sync',
	godot_js_is_ime_focused__sig: 'i',
	godot_js_is_ime_focused: function () {
		return GodotInputTT.ime_active ? 1 : 0;
	},

	// Gamepad / Paste / Drop stubs
	godot_js_input_gamepad_cb__proxy: 'sync',
	godot_js_input_gamepad_cb__sig: 'vi',
	godot_js_input_gamepad_cb: function () {},

	godot_js_input_gamepad_sample__proxy: 'sync',
	godot_js_input_gamepad_sample__sig: 'i',
	godot_js_input_gamepad_sample: function () { return 0; },

	godot_js_input_gamepad_sample_count__proxy: 'sync',
	godot_js_input_gamepad_sample_count__sig: 'i',
	godot_js_input_gamepad_sample_count: function () { return 0; },

	godot_js_input_gamepad_sample_get__proxy: 'sync',
	godot_js_input_gamepad_sample_get__sig: 'iiiiiii',
	godot_js_input_gamepad_sample_get: function () { return 0; },

	godot_js_input_paste_cb__proxy: 'sync',
	godot_js_input_paste_cb__sig: 'vi',
	godot_js_input_paste_cb: function () {},

	godot_js_input_drop_files_cb__proxy: 'sync',
	godot_js_input_drop_files_cb__sig: 'vi',
	godot_js_input_drop_files_cb: function () {},
};

autoAddDeps(GodotInputTT, '$GodotInputTT');
mergeInto(LibraryManager.library, GodotInputTT);
