def can_build(env, platform):
    return True


def configure(env):
    pass


def get_doc_classes():
    return [
        "AssetBundleGroup",
        "AssetBundleConfig",
        "AssetManifest",
        "AssetBundleBuilder",
        "AssetOperation",
        "AssetLoadRequest",
        "AssetManager",
    ]


def get_doc_path():
    return "doc_classes"
