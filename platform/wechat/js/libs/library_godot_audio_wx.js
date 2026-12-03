/**
 * WeChat Mini Game Audio JS library backed by wx.createWebAudioContext().
 * WeChat Mini Game does not support AudioWorklet; sample playback is routed directly
 * through WebAudioContext AudioBufferSourceNode with lifecycle interruption handling.
 */
const GodotAudioWX = {
	$GodotAudioWX__deps: ['$GodotRuntime'],
	$GodotAudioWX: {
		ctx: null,
		script: null,
		streams: new Map(),
		playbacks: new Map(),
		buses: [],
		finished_cb: null,

		createContext: function () {
			if (GodotAudioWX.ctx) {
				return GodotAudioWX.ctx;
			}
			if (typeof wx !== 'undefined' && typeof wx.createWebAudioContext === 'function') {
				GodotAudioWX.ctx = wx.createWebAudioContext();
			} else if (typeof AudioContext !== 'undefined') {
				GodotAudioWX.ctx = new AudioContext();
			}
			if (GodotAudioWX.ctx && typeof wx !== 'undefined') {
				if (typeof wx.onHide === 'function') {
					wx.onHide(function () {
						if (GodotAudioWX.ctx && typeof GodotAudioWX.ctx.suspend === 'function') {
							GodotAudioWX.ctx.suspend();
						}
					});
				}
				if (typeof wx.onShow === 'function') {
					wx.onShow(function () {
						if (GodotAudioWX.ctx && typeof GodotAudioWX.ctx.resume === 'function') {
							GodotAudioWX.ctx.resume();
						}
					});
				}
				if (typeof wx.onAudioInterruptionBegin === 'function') {
					wx.onAudioInterruptionBegin(function () {
						if (GodotAudioWX.ctx && typeof GodotAudioWX.ctx.suspend === 'function') {
							GodotAudioWX.ctx.suspend();
						}
					});
				}
				if (typeof wx.onAudioInterruptionEnd === 'function') {
					wx.onAudioInterruptionEnd(function () {
						if (GodotAudioWX.ctx && typeof GodotAudioWX.ctx.resume === 'function') {
							GodotAudioWX.ctx.resume();
						}
					});
				}
			}
			return GodotAudioWX.ctx;
		},

		dbToLinear: function (db) {
			return Math.pow(10, db / 20);
		},

		getBusGain: function (idx) {
			if (!GodotAudioWX.ctx) {
				return null;
			}
			while (GodotAudioWX.buses.length <= idx) {
				const gain = GodotAudioWX.ctx.createGain();
				gain.connect(GodotAudioWX.ctx.destination);
				GodotAudioWX.buses.push({ gain: gain, volume_db: 0, mute: false, solo: false });
			}
			return GodotAudioWX.buses[idx].gain;
		},
	},

	godot_audio_is_available__proxy: 'sync',
	godot_audio_is_available__sig: 'i',
	godot_audio_is_available: function () {
		return ((typeof wx !== 'undefined' && typeof wx.createWebAudioContext === 'function') || typeof AudioContext !== 'undefined') ? 1 : 0;
	},

	godot_audio_has_worklet__proxy: 'sync',
	godot_audio_has_worklet__sig: 'i',
	godot_audio_has_worklet: function () {
		// AudioWorklet is unavailable in WeChat Mini Game.
		return 0;
	},

	godot_audio_has_script_processor__proxy: 'sync',
	godot_audio_has_script_processor__sig: 'i',
	godot_audio_has_script_processor: function () {
		return ((typeof wx !== 'undefined' && typeof wx.createWebAudioContext === 'function') || typeof AudioContext !== 'undefined') ? 1 : 0;
	},

	godot_audio_init__proxy: 'sync',
	godot_audio_init__sig: 'iiiii',
	godot_audio_init: function (p_mix_rate, p_latency, p_state_cb, p_latency_cb) {
		const ctx = GodotAudioWX.createContext();
		if (!ctx) {
			return 2;
		}
		const sampleRate = ctx.sampleRate || 44100;
		GodotRuntime.setHeapValue(p_mix_rate, sampleRate, 'i32');
		if (p_state_cb) {
			const cb = GodotRuntime.get_func(p_state_cb);
			cb(1); // running
		}
		if (p_latency_cb) {
			const lcb = GodotRuntime.get_func(p_latency_cb);
			lcb(ctx.baseLatency || 0.02);
		}
		return 2;
	},

	godot_audio_resume__proxy: 'sync',
	godot_audio_resume__sig: 'v',
	godot_audio_resume: function () {
		if (GodotAudioWX.ctx && typeof GodotAudioWX.ctx.resume === 'function') {
			GodotAudioWX.ctx.resume();
		}
	},

	godot_audio_input_start__proxy: 'sync',
	godot_audio_input_start__sig: 'i',
	godot_audio_input_start: function () { return 1; },

	godot_audio_input_stop__proxy: 'sync',
	godot_audio_input_stop__sig: 'v',
	godot_audio_input_stop: function () {},

	// Sample playback API (primary audio path on WeChat Mini Game)
	godot_audio_sample_stream_is_registered__proxy: 'sync',
	godot_audio_sample_stream_is_registered__sig: 'ii',
	godot_audio_sample_stream_is_registered: function (p_stream_id) {
		return GodotAudioWX.streams.has(GodotRuntime.parseString(p_stream_id)) ? 1 : 0;
	},

	godot_audio_sample_register_stream__proxy: 'sync',
	godot_audio_sample_register_stream__sig: 'viiiiii',
	godot_audio_sample_register_stream: function (p_stream_id, p_frames_buf, p_frames_total, p_loop_mode, p_loop_begin, p_loop_end) {
		const ctx = GodotAudioWX.createContext();
		if (!ctx || p_frames_total <= 0) {
			return;
		}
		const id = GodotRuntime.parseString(p_stream_id);
		const loopMode = GodotRuntime.parseString(p_loop_mode);
		const channels = 2;
		const frameCount = Math.floor(p_frames_total / channels);
		const buffer = ctx.createBuffer(channels, frameCount, ctx.sampleRate || 44100);
		const left = buffer.getChannelData(0);
		const right = buffer.getChannelData(1);
		const baseIdx = p_frames_buf >> 2;
		for (let i = 0; i < frameCount; i++) {
			left[i] = HEAPF32[baseIdx + i * 2];
			right[i] = HEAPF32[baseIdx + i * 2 + 1];
		}
		GodotAudioWX.streams.set(id, {
			buffer: buffer,
			loop: loopMode !== 'disabled',
			loopBegin: p_loop_begin / (ctx.sampleRate || 44100),
			loopEnd: p_loop_end / (ctx.sampleRate || 44100),
		});
	},

	godot_audio_sample_unregister_stream__proxy: 'sync',
	godot_audio_sample_unregister_stream__sig: 'vi',
	godot_audio_sample_unregister_stream: function (p_stream_id) {
		GodotAudioWX.streams.delete(GodotRuntime.parseString(p_stream_id));
	},

	godot_audio_sample_start__proxy: 'sync',
	godot_audio_sample_start__sig: 'viiiffii',
	godot_audio_sample_start: function (p_playback_id, p_stream_id, p_bus_index, p_offset, p_pitch_scale, p_volume_ptr, p_paused) {
		const ctx = GodotAudioWX.createContext();
		if (!ctx) {
			return;
		}
		const pbId = GodotRuntime.parseString(p_playback_id);
		const stream = GodotAudioWX.streams.get(GodotRuntime.parseString(p_stream_id));
		if (!stream) {
			return;
		}
		const source = ctx.createBufferSource();
		source.buffer = stream.buffer;
		source.loop = stream.loop;
		if (stream.loop && stream.loopEnd > stream.loopBegin) {
			source.loopStart = stream.loopBegin;
			source.loopEnd = stream.loopEnd;
		}
		source.playbackRate.value = p_pitch_scale || 1.0;

		const gain = ctx.createGain();
		const vol = p_volume_ptr ? HEAPF32[p_volume_ptr >> 2] : 1.0;
		gain.gain.value = vol;
		source.connect(gain);
		gain.connect(GodotAudioWX.getBusGain(p_bus_index || 0) || ctx.destination);

		const entry = {
			source: source,
			gain: gain,
			active: !p_paused,
			startedAt: ctx.currentTime,
			offset: p_offset || 0,
		};
		GodotAudioWX.playbacks.set(pbId, entry);

		source.onended = function () {
			entry.active = false;
			GodotAudioWX.playbacks.delete(pbId);
			if (GodotAudioWX.finished_cb) {
				const ptr = GodotRuntime.allocString(pbId);
				GodotAudioWX.finished_cb(ptr);
				GodotRuntime.free(ptr);
			}
		};

		if (!p_paused) {
			source.start(0, p_offset || 0);
		}
	},

	godot_audio_sample_stop__proxy: 'sync',
	godot_audio_sample_stop__sig: 'vi',
	godot_audio_sample_stop: function (p_playback_id) {
		const pbId = GodotRuntime.parseString(p_playback_id);
		const entry = GodotAudioWX.playbacks.get(pbId);
		if (!entry) {
			return;
		}
		entry.active = false;
		try {
			entry.source.stop();
		} catch (e) { /* already stopped */ }
		GodotAudioWX.playbacks.delete(pbId);
	},

	godot_audio_sample_set_pause__proxy: 'sync',
	godot_audio_sample_set_pause__sig: 'vii',
	godot_audio_sample_set_pause: function (p_playback_id, p_pause) {
		const entry = GodotAudioWX.playbacks.get(GodotRuntime.parseString(p_playback_id));
		if (entry && entry.gain) {
			entry.gain.gain.value = p_pause ? 0 : 1;
		}
	},

	godot_audio_sample_is_active__proxy: 'sync',
	godot_audio_sample_is_active__sig: 'ii',
	godot_audio_sample_is_active: function (p_playback_id) {
		const entry = GodotAudioWX.playbacks.get(GodotRuntime.parseString(p_playback_id));
		return (entry && entry.active) ? 1 : 0;
	},

	godot_audio_get_sample_playback_position__proxy: 'sync',
	godot_audio_get_sample_playback_position__sig: 'di',
	godot_audio_get_sample_playback_position: function (p_playback_id) {
		const entry = GodotAudioWX.playbacks.get(GodotRuntime.parseString(p_playback_id));
		if (!entry || !GodotAudioWX.ctx) {
			return 0;
		}
		return entry.offset + Math.max(0, GodotAudioWX.ctx.currentTime - entry.startedAt);
	},

	godot_audio_sample_update_pitch_scale__proxy: 'sync',
	godot_audio_sample_update_pitch_scale__sig: 'vif',
	godot_audio_sample_update_pitch_scale: function (p_playback_id, p_pitch_scale) {
		const entry = GodotAudioWX.playbacks.get(GodotRuntime.parseString(p_playback_id));
		if (entry && entry.source && entry.source.playbackRate) {
			entry.source.playbackRate.value = p_pitch_scale;
		}
	},

	godot_audio_sample_set_volumes_linear__proxy: 'sync',
	godot_audio_sample_set_volumes_linear__sig: 'viiiii',
	godot_audio_sample_set_volumes_linear: function (p_playback_id, p_buses_buf, p_buses_size, p_volumes_buf, p_volumes_size) {
		const entry = GodotAudioWX.playbacks.get(GodotRuntime.parseString(p_playback_id));
		if (entry && entry.gain && p_volumes_size > 0) {
			entry.gain.gain.value = HEAPF32[p_volumes_buf >> 2];
		}
	},

	godot_audio_sample_set_finished_callback__proxy: 'sync',
	godot_audio_sample_set_finished_callback__sig: 'vi',
	godot_audio_sample_set_finished_callback: function (p_callback) {
		GodotAudioWX.finished_cb = GodotRuntime.get_func(p_callback);
	},

	godot_audio_sample_bus_set_count__proxy: 'sync',
	godot_audio_sample_bus_set_count__sig: 'vi',
	godot_audio_sample_bus_set_count: function (p_count) {
		if (p_count > 0) {
			GodotAudioWX.getBusGain(p_count - 1);
		}
	},

	godot_audio_sample_bus_remove__proxy: 'sync',
	godot_audio_sample_bus_remove__sig: 'vi',
	godot_audio_sample_bus_remove: function () {},

	godot_audio_sample_bus_add__proxy: 'sync',
	godot_audio_sample_bus_add__sig: 'vi',
	godot_audio_sample_bus_add: function () {},

	godot_audio_sample_bus_move__proxy: 'sync',
	godot_audio_sample_bus_move__sig: 'vii',
	godot_audio_sample_bus_move: function () {},

	godot_audio_sample_bus_set_send__proxy: 'sync',
	godot_audio_sample_bus_set_send__sig: 'vii',
	godot_audio_sample_bus_set_send: function () {},

	godot_audio_sample_bus_set_volume_db__proxy: 'sync',
	godot_audio_sample_bus_set_volume_db__sig: 'vif',
	godot_audio_sample_bus_set_volume_db: function (p_bus, p_volume_db) {
		const gain = GodotAudioWX.getBusGain(p_bus);
		if (gain && GodotAudioWX.buses[p_bus]) {
			GodotAudioWX.buses[p_bus].volume_db = p_volume_db;
			if (!GodotAudioWX.buses[p_bus].mute) {
				gain.gain.value = GodotAudioWX.dbToLinear(p_volume_db);
			}
		}
	},

	godot_audio_sample_bus_set_solo__proxy: 'sync',
	godot_audio_sample_bus_set_solo__sig: 'vii',
	godot_audio_sample_bus_set_solo: function () {},

	godot_audio_sample_bus_set_mute__proxy: 'sync',
	godot_audio_sample_bus_set_mute__sig: 'vii',
	godot_audio_sample_bus_set_mute: function (p_bus, p_enable) {
		const gain = GodotAudioWX.getBusGain(p_bus);
		if (gain && GodotAudioWX.buses[p_bus]) {
			GodotAudioWX.buses[p_bus].mute = !!p_enable;
			gain.gain.value = p_enable ? 0 : GodotAudioWX.dbToLinear(GodotAudioWX.buses[p_bus].volume_db);
		}
	},

	// Worklet & ScriptProcessor stubs (disabled in WeChat Mini Game)
	godot_audio_worklet_create__proxy: 'sync',
	godot_audio_worklet_create__sig: 'ii',
	godot_audio_worklet_create: function () { return 1; },

	godot_audio_worklet_start__proxy: 'sync',
	godot_audio_worklet_start__sig: 'viiiii',
	godot_audio_worklet_start: function () {},

	godot_audio_worklet_start_no_threads__proxy: 'sync',
	godot_audio_worklet_start_no_threads__sig: 'viiiiii',
	godot_audio_worklet_start_no_threads: function () {},

	godot_audio_worklet_state_add__proxy: 'sync',
	godot_audio_worklet_state_add__sig: 'iiii',
	godot_audio_worklet_state_add: function () { return 0; },

	godot_audio_worklet_state_get__proxy: 'sync',
	godot_audio_worklet_state_get__sig: 'iii',
	godot_audio_worklet_state_get: function () { return 0; },

	godot_audio_worklet_state_wait__proxy: 'sync',
	godot_audio_worklet_state_wait__sig: 'iiiii',
	godot_audio_worklet_state_wait: function () { return 0; },

	godot_audio_script_create__proxy: 'sync',
	godot_audio_script_create__sig: 'iii',
	godot_audio_script_create: function (p_buffer_length, p_channel_count) {
		const ctx = GodotAudioWX.createContext();
		if (!ctx) {
			return 1;
		}
		const reqLen = GodotRuntime.getHeapValue(p_buffer_length, 'i32');
		const bufLen = Math.min(16384, Math.max(256, reqLen || 2048));
		if (typeof ctx.createScriptProcessor === 'function') {
			try {
				GodotAudioWX.script = ctx.createScriptProcessor(bufLen, 0, p_channel_count || 2);
				if (GodotAudioWX.script && GodotAudioWX.script.bufferSize) {
					GodotRuntime.setHeapValue(p_buffer_length, GodotAudioWX.script.bufferSize, 'i32');
				}
			} catch (e) {
				GodotAudioWX.script = null;
			}
		}
		// Return OK even if createScriptProcessor is unavailable so Sample Playback remains active.
		return 0;
	},

	godot_audio_script_start__proxy: 'sync',
	godot_audio_script_start__sig: 'viiiii',
	godot_audio_script_start: function (p_in_buf, p_in_size, p_out_buf, p_out_size, p_cb) {
		if (!GodotAudioWX.script || !GodotAudioWX.ctx) {
			return;
		}
		const onprocess = GodotRuntime.get_func(p_cb);
		GodotAudioWX.script.onaudioprocess = function (event) {
			onprocess();
			const outb = GodotRuntime.heapSub(HEAPF32, p_out_buf, p_out_size);
			const output = event.outputBuffer;
			const channels = output.numberOfChannels;
			for (let ch = 0; ch < channels; ch++) {
				const data = output.getChannelData(ch);
				for (let sample = 0; sample < data.length; sample++) {
					data[sample] = outb[sample * channels + ch];
				}
			}
		};
		GodotAudioWX.script.connect(GodotAudioWX.ctx.destination);
	},
};

autoAddDeps(GodotAudioWX, '$GodotAudioWX');
mergeInto(LibraryManager.library, GodotAudioWX);
