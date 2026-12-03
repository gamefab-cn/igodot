/**
 * WeChat Mini Game preloader supporting:
 * 1. Local subpackage loading (wx.loadSubpackage)
 * 2. Local package file reading (FileSystemManager.readFile)
 * 3. Remote CDN .pck download with USER_DATA_PATH hash caching
 */
const WeChatPreloader = function () { // eslint-disable-line no-unused-vars
	this.preloadedFiles = [];
	this._progressFunc = null;

	this.setProgressFunc = function (callback) {
		this._progressFunc = callback;
	};

	this._notifyProgress = function (loaded, total) {
		if (typeof this._progressFunc === 'function') {
			this._progressFunc(loaded, total);
		}
	};

	this.loadSubpackage = function (name) {
		if (!name || typeof wx === 'undefined' || typeof wx.loadSubpackage !== 'function') {
			return Promise.resolve();
		}
		const me = this;
		return new Promise(function (resolve, reject) {
			const task = wx.loadSubpackage({
				name: name,
				success: function () {
					resolve();
				},
				fail: function (err) {
					reject(new Error(`Failed to load subpackage '${name}': ${JSON.stringify(err)}`));
				},
			});
			if (task && typeof task.onProgressUpdate === 'function') {
				task.onProgressUpdate(function (res) {
					me._notifyProgress(res.totalBytesWritten || 0, res.totalBytesExpectedToWrite || 0);
				});
			}
		});
	};

	this.readLocalFile = function (filePath) {
		return new Promise(function (resolve, reject) {
			if (typeof wx === 'undefined' || typeof wx.getFileSystemManager !== 'function') {
				reject(new Error('wx.getFileSystemManager is unavailable'));
				return;
			}
			const fs = wx.getFileSystemManager();
			fs.readFile({
				filePath: filePath,
				success: function (res) {
					resolve(res.data);
				},
				fail: function (err) {
					reject(new Error(`Failed to read local file '${filePath}': ${JSON.stringify(err)}`));
				},
			});
		});
	};

	this.downloadWithCache = function (url, cacheFileName) {
		const me = this;
		return new Promise(function (resolve, reject) {
			if (typeof wx === 'undefined' || typeof wx.getFileSystemManager !== 'function') {
				reject(new Error('wx API is unavailable'));
				return;
			}
			const fs = wx.getFileSystemManager();
			const cacheDir = `${wx.env.USER_DATA_PATH}/godot_pck_cache`;
			const cachePath = `${cacheDir}/${cacheFileName}`;

			try {
				fs.mkdirSync(cacheDir, true);
			} catch (e) {
				// Directory may already exist.
			}

			// Check local cache hit first.
			try {
				fs.accessSync(cachePath);
				me.readLocalFile(cachePath).then(resolve).catch(reject);
				return;
			} catch (e) {
				// Cache miss; proceed to download.
			}

			const task = wx.downloadFile({
				url: url,
				filePath: cachePath,
				success: function (res) {
					if (res.statusCode && res.statusCode >= 200 && res.statusCode < 300) {
						me.readLocalFile(cachePath).then(resolve).catch(reject);
					} else {
						try {
							fs.unlinkSync(cachePath);
						} catch (e) { /* ignore */ }
						reject(new Error(`HTTP ${res.statusCode} while downloading '${url}'`));
					}
				},
				fail: function (err) {
					reject(new Error(`Failed to download '${url}': ${JSON.stringify(err)}`));
				},
			});

			if (task && typeof task.onProgressUpdate === 'function') {
				task.onProgressUpdate(function (res) {
					me._notifyProgress(res.totalBytesWritten || 0, res.totalBytesExpectedToWrite || 0);
				});
			}
		});
	};

	this.preload = function (pathOrBuffer, destPath) {
		const me = this;
		if (pathOrBuffer instanceof ArrayBuffer) {
			this.preloadedFiles.push({
				path: destPath,
				buffer: new Uint8Array(pathOrBuffer),
			});
			return Promise.resolve();
		}
		if (ArrayBuffer.isView(pathOrBuffer)) {
			this.preloadedFiles.push({
				path: destPath,
				buffer: new Uint8Array(pathOrBuffer.buffer, pathOrBuffer.byteOffset, pathOrBuffer.byteLength),
			});
			return Promise.resolve();
		}
		if (typeof pathOrBuffer === 'string') {
			const isRemote = pathOrBuffer.startsWith('https://') || pathOrBuffer.startsWith('http://');
			let cacheKey = destPath || pathOrBuffer;
			if (isRemote) {
				const cleanUrl = pathOrBuffer.split('?')[0].split('#')[0];
				const parts = cleanUrl.split('/');
				const urlBase = parts[parts.length - 1];
				if (urlBase) {
					cacheKey = urlBase;
				}
				if (!cacheKey.endsWith('.bin')) {
					cacheKey += '.bin';
				}
			}
			const loader = isRemote
				? this.downloadWithCache(pathOrBuffer, cacheKey.replace(/[^a-zA-Z0-9._-]/g, '_'))
				: this.readLocalFile(pathOrBuffer);
			return loader.then(function (buf) {
				me.preloadedFiles.push({
					path: destPath || pathOrBuffer,
					buffer: new Uint8Array(buf),
				});
			});
		}
		return Promise.reject(new Error('Invalid object for WeChatPreloader.preload'));
	};
};
