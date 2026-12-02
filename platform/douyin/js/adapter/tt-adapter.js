/**
 * Lightweight Douyin Mini Game DOM/BOM adapter tailored for iGodot (Godot 4.8).
 * Creates the single on-screen canvas and exposes minimal window/document/navigator shims.
 */
require('./performance.js');

(function () {
	const root = typeof GameGlobal !== 'undefined' ? GameGlobal : (typeof globalThis !== 'undefined' ? globalThis : {});

	const sysInfo = (typeof tt !== 'undefined' && typeof tt.getSystemInfoSync === 'function')
		? tt.getSystemInfoSync()
		: { windowWidth: 375, windowHeight: 667, screenWidth: 375, screenHeight: 667, pixelRatio: 2, platform: 'devtools', system: 'Douyin', language: 'zh_CN' };

	const winInfo = (typeof tt !== 'undefined' && typeof tt.getWindowInfo === 'function')
		? tt.getWindowInfo()
		: sysInfo;

	const appBaseInfo = (typeof tt !== 'undefined' && typeof tt.getAppBaseInfo === 'function')
		? tt.getAppBaseInfo()
		: sysInfo;

	const deviceInfo = (typeof tt !== 'undefined' && typeof tt.getDeviceInfo === 'function')
		? tt.getDeviceInfo()
		: sysInfo;

	// The first tt.createCanvas() call creates the on-screen primary canvas in Douyin Mini Game.
	const mainCanvas = root.canvas || (typeof tt !== 'undefined' && typeof tt.createCanvas === 'function' ? tt.createCanvas() : null);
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
				right: winInfo.windowWidth || 375,
				bottom: winInfo.windowHeight || 667,
				width: winInfo.windowWidth || 375,
				height: winInfo.windowHeight || 667,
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
			if (lower === 'canvas' && typeof tt !== 'undefined' && typeof tt.createCanvas === 'function') {
				return tt.createCanvas();
			}
			if (lower === 'img' && typeof tt !== 'undefined' && typeof tt.createImage === 'function') {
				return tt.createImage();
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

	const lang = (appBaseInfo.language || sysInfo.language || 'zh_CN').replace('_', '-');
	const _navigator = {
		userAgent: `DouyinMiniGame/${deviceInfo.platform || 'unknown'} (${deviceInfo.system || 'unknown'})`,
		platform: deviceInfo.platform || 'DouyinMiniGame',
		language: lang,
		languages: [lang],
		hardwareConcurrency: 1,
		maxTouchPoints: 5,
		onLine: true,
	};

	const _window = root.window || root;
	_window.window = _window;
	_window.self = _window;
	_window.top = _window;
	_window.parent = _window;
	_window.canvas = mainCanvas;
	_window.document = _document;
	_window.navigator = _navigator;
	_window.devicePixelRatio = winInfo.pixelRatio || 1;
	_window.innerWidth = winInfo.windowWidth || 375;
	_window.innerHeight = winInfo.windowHeight || 667;
	_window.screen = {
		width: winInfo.screenWidth || winInfo.windowWidth || 375,
		height: winInfo.screenHeight || winInfo.windowHeight || 667,
		availWidth: winInfo.windowWidth || 375,
		availHeight: winInfo.windowHeight || 667,
	};
	_window.location = {
		href: 'douyin://game/',
		protocol: 'https:',
		host: 'douyin.minigame',
		hostname: 'douyin.minigame',
		pathname: '/',
		search: '',
		hash: '',
	};
	_window.addEventListener = _window.addEventListener || addEventListener;
	_window.removeEventListener = _window.removeEventListener || removeEventListener;
	_window.dispatchEvent = _window.dispatchEvent || dispatchEvent;

	if (typeof _window.HTMLCanvasElement === 'undefined') {
		_window.HTMLCanvasElement = mainCanvas ? mainCanvas.constructor : function HTMLCanvasElement() {};
	}
	if (typeof _window.requestAnimationFrame === 'undefined' && mainCanvas && mainCanvas.requestAnimationFrame) {
		_window.requestAnimationFrame = mainCanvas.requestAnimationFrame.bind(mainCanvas);
		_window.cancelAnimationFrame = mainCanvas.cancelAnimationFrame.bind(mainCanvas);
	}

	// Keep dimensions synced on window resize.
	if (typeof tt !== 'undefined' && typeof tt.onWindowResize === 'function') {
		tt.onWindowResize(function (res) {
			const size = (res && res.size) ? res.size : res;
			if (size && size.windowWidth && size.windowHeight) {
				_window.innerWidth = size.windowWidth;
				_window.innerHeight = size.windowHeight;
				_window.dispatchEvent({ type: 'resize' });
			}
		});
	}

	root.window = _window;
	root.self = _window;
	root.document = _document;
	root.navigator = _navigator;
	root.canvas = mainCanvas;

	module.exports = {
		window: _window,
		document: _document,
		navigator: _navigator,
		canvas: mainCanvas,
	};
}());
