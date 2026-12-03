/**
 * Douyin Mini Game Engine wrapper exported via CommonJS and GameGlobal.
 */
const Engine = (function () {
	const preloader = new DouyinPreloader();

	function Engine(initConfig) { // eslint-disable-line no-shadow
		this.config = new DouyinInternalConfig(initConfig);
		this.rtenv = null;
	}

	Engine.prototype.init = function () {
		if (this.rtenv) {
			return Promise.resolve();
		}
		const me = this;
		preloader.setProgressFunc(this.config.onProgress);
		const subpkgPromise = this.config.wasmSubpackage
			? preloader.loadSubpackage(this.config.wasmSubpackage)
			: Promise.resolve();

		return subpkgPromise.then(function () {
			return Godot(me.config.getModuleConfig());
		}).then(function (module) {
			const paths = me.config.persistentPaths;
			return module.initFS(paths).then(function () {
				me.rtenv = module;
			});
		});
	};

	Engine.prototype.preloadFile = function (file, path) {
		return preloader.preload(file, path);
	};

	Engine.prototype.start = function (override) {
		this.config.update(override);
		const me = this;
		return me.init().then(function () {
			if (!me.rtenv) {
				return Promise.reject(new Error('Engine must be initialized before starting'));
			}
			const config = me.config.getGodotConfig(function () {
				me.rtenv = null;
			});
			me.rtenv.initConfig(config);
			for (let i = 0; i < preloader.preloadedFiles.length; i++) {
				const file = preloader.preloadedFiles[i];
				me.rtenv.copyToFS(file.path, file.buffer);
			}
			preloader.preloadedFiles.length = 0;
			me.rtenv.callMain(me.config.args);
			return Promise.resolve();
		});
	};

	Engine.prototype.startGame = function (override) {
		this.config.update(override);
		const exe = this.config.executable || 'godot';
		const pack = this.config.mainPack || `${exe}.pck`;
		const packSource = this.config.pckUrl || pack;
		this.config.args = ['--main-pack', pack].concat(this.config.args);
		const me = this;
		const loadPack = this.config.pckSubpackage
			? preloader.loadSubpackage(this.config.pckSubpackage).then(function () {
				return me.preloadFile(packSource, pack);
			})
			: this.preloadFile(packSource, pack);
		return Promise.all([
			this.init(),
			loadPack,
		]).then(function () {
			return me.start();
		});
	};

	Engine.prototype.copyToFS = function (path, buffer) {
		if (!this.rtenv) {
			throw new Error('Engine must be initialized before copying files');
		}
		this.rtenv.copyToFS(path, buffer);
	};

	Engine.prototype.requestQuit = function () {
		if (this.rtenv) {
			this.rtenv.request_quit();
		}
	};

	Engine.prototype.forceQuit = function () {
		if (this.rtenv) {
			this.rtenv.force_quit();
		}
	};

	return Engine;
}());

if (typeof GameGlobal !== 'undefined') {
	GameGlobal.Engine = Engine;
}
if (typeof module !== 'undefined' && module.exports) {
	module.exports = Engine;
}
