/**
 * Lightweight WeChat Mini Game DOM/BOM adapter tailored for iGodot (Godot 4.8).
 * Creates the single on-screen canvas and exposes minimal window/document/navigator shims.
 */
require('./performance.js');

(function () {
	const root = typeof GameGlobal !== 'undefined' ? GameGlobal : (typeof globalThis !== 'undefined' ? globalThis : {});

	const winInfo = (typeof wx !== 'undefined' && typeof wx.getWindowInfo === 'function')
		? wx.getWindowInfo()
		: ((typeof wx !== 'undefined' && typeof wx.getSystemInfoSync === 'function')
			? wx.getSystemInfoSync()
			: { windowWidth: 375, windowHeight: 667, screenWidth: 375, screenHeight: 667, pixelRatio: 2 });

	const appBaseInfo = (typeof wx !== 'undefined' && typeof wx.getAppBaseInfo === 'function')
		? wx.getAppBaseInfo()
		: { language: 'zh_CN' };

	const deviceInfo = (typeof wx !== 'undefined' && typeof wx.getDeviceInfo === 'function')
		? wx.getDeviceInfo()
		: { platform: 'devtools', system: 'WeChat' };

	// The first wx.createCanvas() call creates the on-screen primary canvas in WeChat Mini Game.
	const mainCanvas = root.canvas || (typeof wx !== 'undefined' && typeof wx.createCanvas === 'function' ? wx.createCanvas() : null);
	if (mainCanvas) {
		mainCanvas.id = 'canvas';
		mainCanvas.style = mainCanvas.style || {};
		mainCanvas.tabIndex = 0;
		mainCanvas.focus = mainCanvas.focus || function () {};
		mainCanvas.blur = mainCanvas.blur || function () {};
		mainCanvas.getBoundingClientRect = mainCanvas.getBoundingClientRect || function () {
			return {
				top: 0,
				left: 0,
				right: winInfo.windowWidth,
				bottom: winInfo.windowHeight,
				width: winInfo.windowWidth,
				height: winInfo.windowHeight,
			};
		};
		mainCanvas.addEventListener = mainCanvas.addEventListener || function () {};
		mainCanvas.removeEventListener = mainCanvas.removeEventListener || function () {};
	}

	const listeners = Object.create(null);
	function addEventListener(type, fn) {
		if (!listeners[type]) {
			listeners[type] = [];
		}
		if (listeners[type].indexOf(fn) === -1) {
			listeners[type].push(fn);
		}
	}
	function removeEventListener(type, fn) {
		const list = listeners[type];
		if (!list) {
			return;
		}
		const idx = list.indexOf(fn);
		if (idx !== -1) {
			list.splice(idx, 1);
		}
	}
	function dispatchEvent(evt) {
		const list = listeners[evt.type];
		if (!list) {
			return;
		}
		for (let i = 0; i < list.length; i++) {
			list[i](evt);
		}
	}

	const _document = {
		readyState: 'complete',
		visibilityState: 'visible',
		hidden: false,
		body: {
			appendChild: function () {},
			removeChild: function () {},
			style: {},
		},
		documentElement: {
			style: {},
		},
		activeElement: mainCanvas,
		getElementById: function (id) {
			return (id === 'canvas' || id === '#canvas') ? mainCanvas : null;
		},
		getElementsByTagName: function (tag) {
			if (tag && tag.toLowerCase() === 'canvas' && mainCanvas) {
				return [mainCanvas];
			}
			return [];
		},
		querySelector: function (sel) {
			if (sel === 'canvas' || sel === '#canvas') {
				return mainCanvas;
			}
			return null;
		},
		createElement: function (tag) {
			const lower = (tag || '').toLowerCase();
			if (lower === 'canvas' && typeof wx !== 'undefined' && typeof wx.createCanvas === 'function') {
				return wx.createCanvas();
			}
			if (lower === 'img' && typeof wx !== 'undefined' && typeof wx.createImage === 'function') {
				return wx.createImage();
			}
			return {
				style: {},
				setAttribute: function () {},
				addEventListener: function () {},
				removeEventListener: function () {},
				appendChild: function () {},
				removeChild: function () {},
				focus: function () {},
				blur: function () {},
			};
		},
		addEventListener: addEventListener,
		removeEventListener: removeEventListener,
		dispatchEvent: dispatchEvent,
	};

	const lang = (appBaseInfo.language || 'zh_CN').replace('_', '-');
	const _navigator = {
		userAgent: `WeChatMiniGame/${deviceInfo.platform || 'unknown'} (${deviceInfo.system || 'unknown'})`,
		platform: deviceInfo.platform || 'WeChatMiniGame',
		language: lang,
		languages: [lang],
		hardwareConcurrency: 1,
		maxTouchPoints: 5,
		onLine: true,
	};

	const _window = root.window || root;
	function safeSet(obj, key, val) {
		try {
			obj[key] = val;
		} catch (e) { /* property may be read-only in DevTools */ }
	}
	safeSet(_window, 'window', _window);
	safeSet(_window, 'self', _window);
	safeSet(_window, 'top', _window);
	safeSet(_window, 'parent', _window);
	safeSet(_window, 'canvas', mainCanvas);
	safeSet(_window, 'document', _document);
	safeSet(_window, 'navigator', _navigator);
	safeSet(_window, 'devicePixelRatio', winInfo.pixelRatio || 1);
	safeSet(_window, 'innerWidth', winInfo.windowWidth || 375);
	safeSet(_window, 'innerHeight', winInfo.windowHeight || 667);
	safeSet(_window, 'screen', {
		width: winInfo.screenWidth || winInfo.windowWidth || 375,
		height: winInfo.screenHeight || winInfo.windowHeight || 667,
		availWidth: winInfo.windowWidth || 375,
		availHeight: winInfo.windowHeight || 667,
	});
	safeSet(_window, 'location', {
		href: 'wechat://game/',
		protocol: 'https:',
		host: 'wechat.minigame',
		hostname: 'wechat.minigame',
		pathname: '/',
		search: '',
		hash: '',
	});
	if (typeof _window.addEventListener !== 'function') {
		safeSet(_window, 'addEventListener', addEventListener);
	}
	if (typeof _window.removeEventListener !== 'function') {
		safeSet(_window, 'removeEventListener', removeEventListener);
	}
	if (typeof _window.dispatchEvent !== 'function') {
		safeSet(_window, 'dispatchEvent', dispatchEvent);
	}

	if (typeof _window.HTMLCanvasElement === 'undefined') {
		safeSet(_window, 'HTMLCanvasElement', mainCanvas ? mainCanvas.constructor : function HTMLCanvasElement() {});
	}
	if (typeof _window.requestAnimationFrame === 'undefined') {
		if (mainCanvas && typeof mainCanvas.requestAnimationFrame === 'function') {
			safeSet(_window, 'requestAnimationFrame', mainCanvas.requestAnimationFrame.bind(mainCanvas));
			safeSet(_window, 'cancelAnimationFrame', mainCanvas.cancelAnimationFrame.bind(mainCanvas));
		} else if (typeof requestAnimationFrame === 'function') {
			safeSet(_window, 'requestAnimationFrame', requestAnimationFrame);
			safeSet(_window, 'cancelAnimationFrame', cancelAnimationFrame);
		}
	}

	// Keep dimensions synced on window resize.
	if (typeof wx !== 'undefined' && typeof wx.onWindowResize === 'function') {
		wx.onWindowResize(function (res) {
			if (res && res.size) {
				safeSet(_window, 'innerWidth', res.size.windowWidth);
				safeSet(_window, 'innerHeight', res.size.windowHeight);
				if (typeof _window.dispatchEvent === 'function') {
					_window.dispatchEvent({ type: 'resize' });
				}
			}
		});
	}

	safeSet(root, 'window', _window);
	safeSet(root, 'self', _window);
	safeSet(root, 'document', _document);
	safeSet(root, 'navigator', _navigator);
	safeSet(root, 'canvas', mainCanvas);

	// Always expose guaranteed writable references for pre_wechat.js (DevTools window.document can be read-only).
	root.__godotWindow = _window;
	root.__godotDocument = _document;
	root.__godotNavigator = _navigator;
	root.__godotCanvas = mainCanvas;

	// If host window.document was read-only (e.g. WeChat DevTools), patch querySelector/getElementById in-place.
	const hostDoc = _window.document || root.document;
	if (hostDoc && hostDoc !== _document) {
		const origQS = typeof hostDoc.querySelector === 'function' ? hostDoc.querySelector.bind(hostDoc) : null;
		safeSet(hostDoc, 'querySelector', function (sel) {
			if (sel === 'canvas' || sel === '#canvas') {
				return mainCanvas;
			}
			return origQS ? origQS(sel) : null;
		});
		const origById = typeof hostDoc.getElementById === 'function' ? hostDoc.getElementById.bind(hostDoc) : null;
		safeSet(hostDoc, 'getElementById', function (id) {
			if (id === 'canvas' || id === '#canvas') {
				return mainCanvas;
			}
			return origById ? origById(id) : null;
		});
		if (typeof hostDoc.createElement !== 'function') {
			safeSet(hostDoc, 'createElement', _document.createElement);
		}
		if (typeof hostDoc.addEventListener !== 'function') {
			safeSet(hostDoc, 'addEventListener', _document.addEventListener);
		}
		if (typeof hostDoc.removeEventListener !== 'function') {
			safeSet(hostDoc, 'removeEventListener', _document.removeEventListener);
		}
	}

	module.exports = {
		window: _window,
		document: _document,
		navigator: _navigator,
		canvas: mainCanvas,
	};
}());
