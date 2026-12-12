#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Write manifest.json (version, size, SHA-256 of every image) for a release.

Usage: make_manifest.py <version> <out.json> <file>...
File names must look like rid-beacon-<target>-v<version>.<bin|uf2>, where
<target> is a chip (esp32c3) or chip-board[-variant] (nrf52840-promicro-sim).
"""
import hashlib
import json
import os
import re
import sys

FLASH = {
    ".bin": "merged image, flash at offset 0x0 (esptool-js)",
    ".uf2": "copy to the UF2 bootloader drive (double-tap RST)",
}


def main() -> int:
    if len(sys.argv) < 4:
        print(__doc__, file=sys.stderr)
        return 2
    version, out, files = sys.argv[1], sys.argv[2], sys.argv[3:]
    tag = "v" + version.lstrip("v")
    builds = []
    for path in sorted(files):
        name = os.path.basename(path)
        m = re.fullmatch(r"rid-beacon-([a-z0-9]+)(?:-([a-z0-9-]+?))?-" + re.escape(tag) + r"(\.bin|\.uf2)", name)
        if not m:
            print(f"unexpected file name: {name}", file=sys.stderr)
            return 1
        with open(path, "rb") as f:
            data = f.read()
        builds.append({
            "chip": m.group(1),
            "board": m.group(2) or "generic",
            "file": name,
            "format": m.group(3)[1:],
            "how": FLASH[m.group(3)],
            "size": len(data),
            "sha256": hashlib.sha256(data).hexdigest(),
        })
    manifest = {"name": "rid-beacon", "version": version.lstrip("v"), "builds": builds}
    with open(out, "w") as f:
        json.dump(manifest, f, indent=2)
        f.write("\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
