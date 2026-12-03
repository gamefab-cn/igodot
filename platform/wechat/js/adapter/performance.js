/**
 * Minimal polyfills for performance.now, TextEncoder, TextDecoder, and URL in WeChat Mini Game.
 */
(function (root) {
	if (!root.performance) {
		const wxPerf = (typeof wx !== 'undefined' && typeof wx.getPerformance === 'function')
			? wx.getPerformance()
			: null;
		const startTime = Date.now();
		root.performance = {
			now: function () {
				if (wxPerf && typeof wxPerf.now === 'function') {
					const val = wxPerf.now();
					// Some Android WeChat versions return microseconds instead of milliseconds.
					return val > 1e12 ? val / 1000 : val;
				}
				return Date.now() - startTime;
			},
		};
	}

	if (typeof root.TextEncoder === 'undefined') {
		root.TextEncoder = function TextEncoder() {};
		root.TextEncoder.prototype.encode = function (str) {
			const utf8 = [];
			for (let i = 0; i < str.length; i++) {
				let charcode = str.charCodeAt(i);
				if (charcode < 0x80) {
					utf8.push(charcode);
				} else if (charcode < 0x800) {
					utf8.push(0xc0 | (charcode >> 6), 0x80 | (charcode & 0x3f));
				} else if (charcode < 0xd800 || charcode >= 0xe000) {
					utf8.push(0xe0 | (charcode >> 12), 0x80 | ((charcode >> 6) & 0x3f), 0x80 | (charcode & 0x3f));
				} else {
					i++;
					charcode = 0x10000 + (((charcode & 0x3ff) << 10) | (str.charCodeAt(i) & 0x3ff));
					utf8.push(
						0xf0 | (charcode >> 18),
						0x80 | ((charcode >> 12) & 0x3f),
						0x80 | ((charcode >> 6) & 0x3f),
						0x80 | (charcode & 0x3f)
					);
				}
			}
			return new Uint8Array(utf8);
		};
	}

	if (typeof root.TextDecoder === 'undefined') {
		root.TextDecoder = function TextDecoder() {};
		root.TextDecoder.prototype.decode = function (bytes) {
			const arr = bytes instanceof Uint8Array ? bytes : new Uint8Array(bytes);
			let out = '';
			let i = 0;
			while (i < arr.length) {
				const c = arr[i++];
				if (c < 0x80) {
					out += String.fromCharCode(c);
				} else if (c >= 0xc0 && c < 0xe0) {
					const c2 = arr[i++];
					out += String.fromCharCode(((c & 0x1f) << 6) | (c2 & 0x3f));
				} else if (c >= 0xe0 && c < 0xf0) {
					const c2 = arr[i++];
					const c3 = arr[i++];
					out += String.fromCharCode(((c & 0x0f) << 12) | ((c2 & 0x3f) << 6) | (c3 & 0x3f));
				} else {
					const c2 = arr[i++];
					const c3 = arr[i++];
					const c4 = arr[i++];
					const cp = (((c & 0x07) << 18) | ((c2 & 0x3f) << 12) | ((c3 & 0x3f) << 6) | (c4 & 0x3f)) - 0x10000;
					out += String.fromCharCode(0xd800 | (cp >> 10), 0xdc00 | (cp & 0x3ff));
				}
			}
			return out;
		};
	}

	if (typeof root.crypto === 'undefined' || typeof root.crypto.getRandomValues !== 'function') {
		root.crypto = root.crypto || {};
		root.crypto.getRandomValues = function (arr) {
			for (let i = 0; i < arr.length; i++) {
				arr[i] = Math.floor(Math.random() * 256);
			}
			return arr;
		};
	}

	if (typeof globalThis !== 'undefined' && globalThis !== root) {
		if (typeof globalThis.performance === 'undefined') {
			globalThis.performance = root.performance;
		}
		if (typeof globalThis.TextEncoder === 'undefined') {
			globalThis.TextEncoder = root.TextEncoder;
		}
		if (typeof globalThis.TextDecoder === 'undefined') {
			globalThis.TextDecoder = root.TextDecoder;
		}
		if (typeof globalThis.crypto === 'undefined') {
			globalThis.crypto = root.crypto;
		}
	}
}(typeof GameGlobal !== 'undefined' ? GameGlobal : (typeof globalThis !== 'undefined' ? globalThis : {})));
