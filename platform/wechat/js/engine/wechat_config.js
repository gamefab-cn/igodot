/**
 * WeChat Mini Game engine configuration adapter.
 * Routes WASM instantiation through WXWebAssembly.instantiate(localPath, imports).
 */
const WeChatInternalConfig = function (initConfig) { // eslint-disable-line no-unused-vars
	const cfg = {
		canvas: null,
		executable: 'godot',
		wasmPath: 'subpackages/wasm/godot.wasm.br',
		wasmSubpackage: 'wasm',
		mainPack: null,
		pckUrl: null,
		pckSubpackage: '',
		locale: null,
		canvasResizePolicy: 2,
		args: [],
		focusCanvas: true,
		experimentalVK: true,
		persistentPaths: ['/userfs'],
		pid: 0,
		onExit: null,
		onProgress: null,
		onPrint: function () {
			console.log.apply(console, Array.from(arguments)); // eslint-disable-line no-console
		},
		onPrintError: function () {
			console.error.apply(console, Array.from(arguments)); // eslint-disable-line no-console
		},
	};

	function Config(opts) {
		this.update(opts);
	}
	Config.prototype = cfg;

	Config.prototype.update = function (opts) {
		const config = opts || {};
		const me = this;
		Object.keys(cfg).forEach(function (key) {
			me[key] = typeof config[key] === 'undefined' ? me[key] : config[key];
		});
	};

	Config.prototype.getModuleConfig = function () {
		const wasmPath = this.wasmPath;
		const canvas = this.canvas || (typeof GameGlobal !== 'undefined' && GameGlobal.canvas) || (typeof window !== 'undefined' && window.canvas) || null;
		return {
			canvas: canvas,
			print: this.onPrint,
			printErr: this.onPrintError,
			thisProgram: this.executable,
			noExitRuntime: false,
			instantiateWasm: function (imports, onSuccess) {
				const wasmApi = (typeof WXWebAssembly !== 'undefined') ? WXWebAssembly : WebAssembly;
				wasmApi.instantiate(wasmPath, imports).then(function (result) {
					onSuccess(result.instance, result.module);
				}).catch(function (err) {
					console.error('[iGodot WeChat] WXWebAssembly.instantiate failed:', wasmPath, err); // eslint-disable-line no-console
					if (typeof wx !== 'undefined' && typeof wx.showModal === 'function') {
						wx.showModal({
							title: 'WASM 加载失败',
							content: `${wasmPath}: ${String(err && err.message ? err.message : err)}`,
							showCancel: false,
						});
					}
				});
				return {};
			},
			locateFile: function (path) {
				return path;
			},
		};
	};

	Config.prototype.getGodotConfig = function (cleanup) {
		if (!this.canvas) {
			if (typeof GameGlobal !== 'undefined' && GameGlobal.canvas) {
				this.canvas = GameGlobal.canvas;
			} else if (typeof window !== 'undefined' && window.canvas) {
				this.canvas = window.canvas;
			}
		}
		if (!this.canvas) {
			throw new Error('No WeChat canvas found. Ensure weapp-adapter.js is loaded first.');
		}

		let locale = this.locale;
		if (!locale) {
			locale = (typeof navigator !== 'undefined' && navigator.language) ? navigator.language : 'zh_CN';
			locale = locale.split('.')[0];
		}
		locale = locale.replace('-', '_');
		const onExit = this.onExit;

		return {
			pid: this.pid,
			canvas: this.canvas,
			canvasResizePolicy: this.canvasResizePolicy,
			locale: locale,
			virtualKeyboard: this.experimentalVK,
			godotPoolSize: 1,
			focusCanvas: this.focusCanvas,
			debugPort: null,
			onExecute: null,
			onTerminatePID: null,
			onExit: function (p_code) {
				cleanup();
				if (typeof onExit === 'function') {
					onExit(p_code);
				}
			},
		};
	};

	return new Config(initConfig);
};
