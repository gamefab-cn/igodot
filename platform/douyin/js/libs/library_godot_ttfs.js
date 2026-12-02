/**
 * Emscripten filesystem backend backed by Douyin Mini Game FileSystemManager.
 * Persists Godot's /userfs (user://) into tt.env.USER_DATA_PATH + '/godot_userfs'.
 */
const TTFS = {
	$TTFS__deps: ['$FS', '$MEMFS'],
	$TTFS: {
		_getRootDir: function () {
			if (typeof tt !== 'undefined' && tt.env && tt.env.USER_DATA_PATH) {
				return `${tt.env.USER_DATA_PATH}/godot_userfs`;
			}
			return null;
		},

		_ensureDirSync: function (fs, dirPath) {
			try {
				fs.accessSync(dirPath);
			} catch (e) {
				try {
					fs.mkdirSync(dirPath, true);
				} catch (err) {
					// Ignore if created concurrently.
				}
			}
		},

		_populateRecursive: function (fs, hostDir, mountPoint, relPath) {
			let entries = [];
			try {
				entries = fs.readdirSync(hostDir) || [];
			} catch (e) {
				return;
			}
			for (let i = 0; i < entries.length; i++) {
				const name = entries[i];
				const hostFull = `${hostDir}/${name}`;
				const vfsRel = relPath ? `${relPath}/${name}` : name;
				const vfsFull = `${mountPoint}/${vfsRel}`;
				try {
					const stat = fs.statSync(hostFull);
					if (stat && typeof stat.isDirectory === 'function' && stat.isDirectory()) {
						try {
							FS.mkdir(vfsFull);
						} catch (e) { /* already exists */ }
						TTFS._populateRecursive(fs, hostFull, mountPoint, vfsRel);
					} else {
						const data = fs.readFileSync(hostFull);
						const bytes = data instanceof ArrayBuffer ? new Uint8Array(data) : new Uint8Array(data.buffer || data);
						FS.writeFile(vfsFull, bytes);
					}
				} catch (e) {
					// Skip unreadable entries.
				}
			}
		},

		_syncToHostRecursive: function (fs, vfsDir, hostDir) {
			TTFS._ensureDirSync(fs, hostDir);
			let entries = [];
			try {
				entries = FS.readdir(vfsDir);
			} catch (e) {
				return;
			}
			const existingSet = Object.create(null);
			for (let i = 0; i < entries.length; i++) {
				const name = entries[i];
				if (name === '.' || name === '..') {
					continue;
				}
				existingSet[name] = true;
				const vfsFull = `${vfsDir}/${name}`;
				const hostFull = `${hostDir}/${name}`;
				try {
					const stat = FS.stat(vfsFull);
					if (FS.isDir(stat.mode)) {
						TTFS._syncToHostRecursive(fs, vfsFull, hostFull);
					} else if (FS.isFile(stat.mode)) {
						const data = FS.readFile(vfsFull);
						fs.writeFileSync(hostFull, data.buffer.slice(data.byteOffset, data.byteOffset + data.byteLength));
					}
				} catch (e) {
					// Continue syncing other files even if one fails (e.g., quota).
				}
			}

			// Remove deleted files on host.
			try {
				const hostEntries = fs.readdirSync(hostDir) || [];
				for (let i = 0; i < hostEntries.length; i++) {
					const name = hostEntries[i];
					if (!existingSet[name]) {
						const hostFull = `${hostDir}/${name}`;
						try {
							const st = fs.statSync(hostFull);
							if (st && typeof st.isDirectory === 'function' && st.isDirectory()) {
								fs.rmdirSync(hostFull, true);
							} else {
								fs.unlinkSync(hostFull);
							}
						} catch (e) { /* ignore */ }
					}
				}
			} catch (e) { /* ignore */ }
		},

		mount: function (mount) {
			return MEMFS.mount.apply(null, arguments);
		},

		syncfs: function (mount, populate, callback) {
			const rootDir = TTFS._getRootDir();
			if (!rootDir || typeof tt === 'undefined' || typeof tt.getFileSystemManager !== 'function') {
				callback(null);
				return;
			}
			const fs = tt.getFileSystemManager();
			const mountSubDir = `${rootDir}${mount.mountpoint}`;
			try {
				TTFS._ensureDirSync(fs, mountSubDir);
				if (populate) {
					TTFS._populateRecursive(fs, mountSubDir, mount.mountpoint, '');
				} else {
					TTFS._syncToHostRecursive(fs, mount.mountpoint, mountSubDir);
				}
				callback(null);
			} catch (err) {
				callback(err);
			}
		},
	},
};

autoAddDeps(TTFS, '$TTFS');
mergeInto(LibraryManager.library, TTFS);
