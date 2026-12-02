/**
 * Douyin Mini Game WebSocket implementation backed by tt.connectSocket.
 * Implements the exact C ABI expected by modules/websocket/emws_peer.cpp.
 */
const GodotWebSocket = {
	$GodotWebSocket__deps: ['$IDHandler', '$GodotRuntime'],
	$GodotWebSocket: {
		create: function (url, protos, p_on_open, p_on_message, p_on_error, p_on_close) {
			if (typeof tt === 'undefined' || typeof tt.connectSocket !== 'function') {
				return 0;
			}
			const state = {
				task: null,
				open: false,
				closing: false,
				protocol: protos && protos.length ? protos[0] : '',
			};
			const id = IDHandler.add(state);
			const opts = { url: url };
			if (protos && protos.length) {
				opts.protocols = protos;
			}
			let task = null;
			try {
				task = tt.connectSocket(opts);
			} catch (e) {
				IDHandler.remove(id);
				return 0;
			}
			state.task = task;

			task.onOpen(function (res) {
				const ref = IDHandler.get(id);
				if (!ref) {
					return;
				}
				ref.open = true;
				const proto = (res && res.header && (res.header['Sec-WebSocket-Protocol'] || res.header['sec-websocket-protocol'])) || ref.protocol || '';
				const c_str = GodotRuntime.allocString(proto);
				p_on_open(c_str);
				GodotRuntime.free(c_str);
			});

			task.onMessage(function (res) {
				const ref = IDHandler.get(id);
				if (!ref) {
					return;
				}
				let buffer = null;
				let is_string = 0;
				if (res.data instanceof ArrayBuffer) {
					buffer = new Uint8Array(res.data);
				} else if (typeof res.data === 'string') {
					is_string = 1;
					buffer = new TextEncoder().encode(res.data);
				} else {
					return;
				}
				const len = buffer.length;
				const out = GodotRuntime.malloc(len);
				HEAPU8.set(buffer, out);
				p_on_message(out, len, is_string);
				GodotRuntime.free(out);
			});

			task.onError(function () {
				const ref = IDHandler.get(id);
				if (!ref) {
					return;
				}
				p_on_error();
			});

			task.onClose(function (res) {
				const ref = IDHandler.get(id);
				if (!ref) {
					return;
				}
				ref.open = false;
				ref.closing = true;
				const code = (res && typeof res.code === 'number') ? res.code : 1000;
				const reason = (res && res.reason) ? String(res.reason) : '';
				const c_str = GodotRuntime.allocString(reason);
				p_on_close(code, c_str, code === 1000 ? 1 : 0);
				GodotRuntime.free(c_str);
			});

			return id;
		},

		send: function (p_id, p_data) {
			const ref = IDHandler.get(p_id);
			if (!ref || !ref.open || !ref.task) {
				return 1;
			}
			ref.task.send({ data: p_data });
			return 0;
		},

		close: function (p_id, p_code, p_reason) {
			const ref = IDHandler.get(p_id);
			if (ref && !ref.closing && ref.task) {
				ref.closing = true;
				ref.task.close({
					code: p_code || 1000,
					reason: p_reason || '',
				});
			}
		},

		destroy: function (p_id) {
			const ref = IDHandler.get(p_id);
			if (!ref) {
				return;
			}
			GodotWebSocket.close(p_id, 3001, 'destroyed');
			IDHandler.remove(p_id);
		},
	},

	godot_js_websocket_create__proxy: 'sync',
	godot_js_websocket_create__sig: 'iiiiiiii',
	godot_js_websocket_create: function (p_ref, p_url, p_proto, p_on_open, p_on_message, p_on_error, p_on_close) {
		const on_open = GodotRuntime.get_func(p_on_open).bind(null, p_ref);
		const on_message = GodotRuntime.get_func(p_on_message).bind(null, p_ref);
		const on_error = GodotRuntime.get_func(p_on_error).bind(null, p_ref);
		const on_close = GodotRuntime.get_func(p_on_close).bind(null, p_ref);
		const url = GodotRuntime.parseString(p_url);
		const protos = GodotRuntime.parseString(p_proto);
		return GodotWebSocket.create(url, protos ? protos.split(',') : [], on_open, on_message, on_error, on_close);
	},

	godot_js_websocket_send__proxy: 'sync',
	godot_js_websocket_send__sig: 'iiiii',
	godot_js_websocket_send: function (p_id, p_buf, p_buf_len, p_raw) {
		const slice = GodotRuntime.heapSlice(HEAPU8, p_buf, p_buf_len);
		const payload = p_raw
			? slice.buffer.slice(slice.byteOffset, slice.byteOffset + slice.byteLength)
			: new TextDecoder().decode(slice);
		return GodotWebSocket.send(p_id, payload);
	},

	godot_js_websocket_buffered_amount__proxy: 'sync',
	godot_js_websocket_buffered_amount__sig: 'ii',
	godot_js_websocket_buffered_amount: function () {
		return 0;
	},

	godot_js_websocket_close__proxy: 'sync',
	godot_js_websocket_close__sig: 'viii',
	godot_js_websocket_close: function (p_id, p_code, p_reason) {
		GodotWebSocket.close(p_id, p_code, GodotRuntime.parseString(p_reason));
	},

	godot_js_websocket_destroy__proxy: 'sync',
	godot_js_websocket_destroy__sig: 'vi',
	godot_js_websocket_destroy: function (p_id) {
		GodotWebSocket.destroy(p_id);
	},
};

autoAddDeps(GodotWebSocket, '$GodotWebSocket');
mergeInto(LibraryManager.library, GodotWebSocket);
