"""Record PlatformIO's resolved flash offsets for release packaging."""

import json
from pathlib import Path

Import("env")  # noqa: F821 - supplied by PlatformIO/SCons

images = [
    {"offset": int(offset, 0), "path": env.subst(path)}
    for offset, path in env.get("FLASH_EXTRA_IMAGES", [])
]
layout = {
    "app_offset": int(env.subst("$ESP32_APP_OFFSET"), 0),
    "extra_images": images,
    "flash_size": env.BoardConfig().get("upload.flash_size"),
}
Path(env.subst("$BUILD_DIR")).mkdir(parents=True, exist_ok=True)
Path(env.subst("$BUILD_DIR"), "build-layout.json").write_text(
    json.dumps(layout, indent=2) + "\n"
)
