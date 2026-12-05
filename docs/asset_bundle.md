# iGodot 多 PCK 资源分包、按需加载与热更新指南（`modules/asset_bundle`）

iGodot 内建 C++ 模块 `modules/asset_bundle` 提供一套轻量化的商业级资源分包与热更新方案，支持：

- **单包安全卸载与覆盖回退**：基于 `PackedData::remove_pack` 与 `ProjectSettings.unload_resource_pack()`，卸载热更包后自动恢复底层包中的旧文件。
- **微信 / 抖音小游戏零 MEMFS 拷贝直读**：远程分包下载至 `${USER_DATA_PATH}/godot_bundles/`（独立于 `WXFS`/`TTFS`），通过 `mgpack://` 与 `FileSystemManager.readSync` 按偏移直读磁盘，避免 iOS 真机 OOM。
- **原生 `.pck` AES-256 加密与 `PACK_FILE_DELTA` 文件级二进制差分**：支持运行时按包传入 256-bit 密钥解密，并自动生成与挂载加密差分补丁包。
- **可编译裁剪**：桌面极简发行版（`misc/profiles/desktop_app_min.py`）默认关闭，零包体开销；也可通过 `module_asset_bundle_enabled=no` 手动关闭。

---

## 1. 构建期分包与生成 `PACK_FILE_DELTA` 差分包

使用 `AssetBundleConfig`、`AssetBundleGroup` 与 `AssetBundleBuilder`（支持编辑器脚本或 CI Headless 模式）：

### GDScript 示例
```gdscript
var group := AssetBundleGroup.new()
group.bundle_name = "chapter1"
group.delivery_mode = AssetBundleGroup.DELIVERY_REMOTE_CDN
group.pack_mode = AssetBundleGroup.PACK_TOGETHER
group.include_paths = PackedStringArray(["res://levels/ch1/**"])
group.tags = PackedStringArray(["chapter1", "preload"])
group.encrypt_files = true
group.encrypt_directory = true

var config := AssetBundleConfig.new()
config.package_name = "my_game"
config.version = "1.1.0"
config.encryption_key = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"
config.enable_delta_patches = true
config.groups = [group]

var builder := AssetBundleBuilder.new()
# 传入上一版本输出目录 previous_build_dir 后，自动生成 PACK_FILE_DELTA 差分包
var report: Dictionary = builder.build_from_config(config, "user://build_v1_1", "user://build_v1_0")
print("Build report: ", report)
```

---

## 2. 运行时初始化、按需下载（边玩边下）与热更新

`AssetManager` 作为引擎内建单例自动暴露给 GDScript 与 C#。

### GDScript 示例
```gdscript
func _ready() -> void:
	# 1. 初始化（编辑器下可设为 MODE_EDITOR_DIRECT 零构建成本直通 res://）
	var init_op := AssetManager.initialize({
		"mode": AssetManager.MODE_ONLINE,
		"cdn_urls": [
			"https://cdn-primary.example.com/my_game",
			"https://cdn-backup.example.com/my_game",
		],
		"decryption_key": "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef",
		"cache_max_bytes": 150 * 1024 * 1024, # 微信/抖音小游戏建议 <= 150MB
		"max_concurrency": 4,
		"retry_count": 3,
		"prefer_delta_patches": true,
		"auto_purge_stale_cache": true,
	})
	await init_op.completed
	if init_op.get_error() != OK:
		push_error("AssetManager init failed: %d" % init_op.get_error())
		return

	# 2. 按 Tag 预下载（若本地存在上一版本基础包，将自动仅下载 PACK_FILE_DELTA 差分包）
	var dl_op := AssetManager.download_by_tag("chapter1")
	dl_op.progress_changed.connect(func(downloaded: int, total: int):
		print("Download progress: %d / %d" % [downloaded, total])
	)
	await dl_op.completed

	# 3. 统一异步加载（若分包未下载/未挂载，会自动触发下载并挂载）
	var req := AssetManager.load_async("res://levels/ch1/main.tscn")
	await req.completed
	if req.get_error() == OK:
		var scene: PackedScene = req.get_resource()
		add_child(scene.instantiate())

func _exit_chapter() -> void:
	# 4. 释放场景引用后安全卸载分包（自动先卸差分包，再卸基础包）
	AssetManager.unload_bundle("chapter1")
```

### C# 示例
```csharp
using Godot;

public partial class Bootstrap : Node
{
	public override async void _Ready()
	{
		var options = new Godot.Collections.Dictionary
		{
			["mode"] = (int)AssetManager.Mode.Online,
			["cdn_urls"] = new string[] { "https://cdn-primary.example.com/my_game" },
			["decryption_key"] = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef",
			["cache_max_bytes"] = 150L * 1024 * 1024,
			["prefer_delta_patches"] = true,
		};

		var initOp = AssetManager.Singleton.Initialize(options);
		await ToSignal(initOp, AssetOperation.SignalName.Completed);

		var req = AssetManager.Singleton.LoadAsync("res://levels/ch1/main.tscn");
		await ToSignal(req, AssetLoadRequest.SignalName.Completed);
		if (req.GetError() == Error.Ok)
		{
			var scene = (PackedScene)req.GetResource();
			AddChild(scene.Instantiate());
		}
	}
}
```

---

## 3. 底层 API（高级用法）

如果仅需直接操控单个 `.pck` 的加密挂载、差分打包与卸载，也可以直接调用底层引擎接口：

- `PCKPacker.add_file_delta(target_path, old_data, new_data, encrypt, compression_level)`
- `PCKPacker.add_file_delta_from_buffer(target_path, delta_data, encrypt)`
- `ProjectSettings.load_resource_pack_encrypted(pack, key_hex, replace_files, offset)`
- `ProjectSettings.unload_resource_pack(pack)`
