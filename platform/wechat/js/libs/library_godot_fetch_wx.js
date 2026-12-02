/**
 * WeChat Mini Game HTTP client implementation backed by wx.request.
 * Implements the exact C ABI expected by platform/web/http_client_web.cpp.
 */
const GodotFetch = {
	$GodotFetch__deps: ['$IDHandler', '$GodotRuntime'],
	$GodotFetch: {
		create: function (method, url, headers, body) {
			const obj = {
				task: null,
				response: null,
				error: null,
				done: false,
				status: 0,
				headers: {},
				chunks: [],
			};
			const id = IDHandler.add(obj);

			if (typeof wx === 'undefined' || typeof wx.request !== 'function') {
				obj.error = new Error('wx.request is unavailable');
				return id;
			}

			const headerObj = {};
			for (let i = 0; i < headers.length; i++) {
				headerObj[headers[i][0]] = headers[i][1];
			}

			const reqOpts = {
				url: url,
				method: method || 'GET',
				header: headerObj,
				responseType: 'arraybuffer',
				success: function (res) {
					const target = IDHandler.get(id);
					if (!target) {
						return;
					}
					target.status = res.statusCode || 200;
					target.headers = res.header || {};
					target.response = res;
					if (res.data instanceof ArrayBuffer) {
						target.chunks.push(new Uint8Array(res.data));
					} else if (typeof res.data === 'string') {
						target.chunks.push(new TextEncoder().encode(res.data));
					}
					target.done = true;
				},
				fail: function (err) {
					const target = IDHandler.get(id);
					if (!target) {
						return;
					}
					target.error = err || new Error('wx.request failed');
				},
			};

			if (body && body.byteLength > 0) {
				reqOpts.data = body.buffer.slice(body.byteOffset, body.byteOffset + body.byteLength);
			}

			obj.task = wx.request(reqOpts);
			return id;
		},

		free: function (id) {
			const obj = IDHandler.get(id);
			if (!obj) {
				return;
			}
			IDHandler.remove(id);
			if (obj.task && typeof obj.task.abort === 'function') {
				try {
					obj.task.abort();
				} catch (e) { /* ignore */ }
			}
		},
	},

	godot_js_fetch_create__proxy: 'sync',
	godot_js_fetch_create__sig: 'iiiiiii',
	godot_js_fetch_create: function (p_method, p_url, p_headers, p_headers_size, p_body, p_body_size) {
		const method = GodotRuntime.parseString(p_method);
		const url = GodotRuntime.parseString(p_url);
		const headers = GodotRuntime.parseStringArray(p_headers, p_headers_size);
		const body = p_body_size ? GodotRuntime.heapSlice(HEAP8, p_body, p_body_size) : null;
		return GodotFetch.create(method, url, headers.map(function (hv) {
			const idx = hv.indexOf(':');
			if (idx <= 0) {
				return [];
			}
			return [hv.slice(0, idx).trim(), hv.slice(idx + 1).trim()];
		}).filter(function (v) {
			return v.length === 2;
		}), body);
	},

	godot_js_fetch_state_get__proxy: 'sync',
	godot_js_fetch_state_get__sig: 'ii',
	godot_js_fetch_state_get: function (p_id) {
		const obj = IDHandler.get(p_id);
		if (!obj || obj.error) {
			return -1;
		}
		if (!obj.response) {
			return 0;
		}
		if (obj.chunks.length > 0) {
			return 1;
		}
		return obj.done ? 2 : 1;
	},

	godot_js_fetch_http_status_get__proxy: 'sync',
	godot_js_fetch_http_status_get__sig: 'ii',
	godot_js_fetch_http_status_get: function (p_id) {
		const obj = IDHandler.get(p_id);
		if (!obj || !obj.response) {
			return 0;
		}
		return obj.status;
	},

	godot_js_fetch_read_headers__proxy: 'sync',
	godot_js_fetch_read_headers__sig: 'iiii',
	godot_js_fetch_read_headers: function (p_id, p_parse_cb, p_ref) {
		const obj = IDHandler.get(p_id);
		if (!obj || !obj.response) {
			return 1;
		}
		const cb = GodotRuntime.get_func(p_parse_cb);
		const arr = [];
		const keys = Object.keys(obj.headers || {});
		for (let i = 0; i < keys.length; i++) {
			arr.push(`${keys[i]}:${obj.headers[keys[i]]}`);
		}
		const c_ptr = GodotRuntime.allocStringArray(arr);
		cb(arr.length, c_ptr, p_ref);
		GodotRuntime.freeStringArray(c_ptr, arr.length);
		return 0;
	},

	godot_js_fetch_read_chunk__proxy: 'sync',
	godot_js_fetch_read_chunk__sig: 'iiii',
	godot_js_fetch_read_chunk: function (p_id, p_buf, p_buf_size) {
		const obj = IDHandler.get(p_id);
		if (!obj || !obj.response) {
			return 0;
		}
		let to_read = p_buf_size;
		let offset = 0;
		while (to_read > 0 && obj.chunks.length > 0) {
			const chunk = obj.chunks[0];
			if (chunk.length > to_read) {
				GodotRuntime.heapCopy(HEAP8, chunk.subarray(0, to_read), p_buf + offset);
				obj.chunks[0] = chunk.subarray(to_read);
				offset += to_read;
				to_read = 0;
			} else {
				GodotRuntime.heapCopy(HEAP8, chunk, p_buf + offset);
				offset += chunk.length;
				to_read -= chunk.length;
				obj.chunks.shift();
			}
		}
		return p_buf_size - to_read;
	},

	godot_js_fetch_is_chunked__proxy: 'sync',
	godot_js_fetch_is_chunked__sig: 'ii',
	godot_js_fetch_is_chunked: function (p_id) {
		const obj = IDHandler.get(p_id);
		if (!obj || !obj.response) {
			return -1;
		}
		return 0;
	},

	godot_js_fetch_free__proxy: 'sync',
	godot_js_fetch_free__sig: 'vi',
	godot_js_fetch_free: function (id) {
		GodotFetch.free(id);
	},
};

autoAddDeps(GodotFetch, '$GodotFetch');
mergeInto(LibraryManager.library, GodotFetch);
