#!/usr/bin/env python3
"""Create the delivery archive, excluding build outputs, caches and the firmware binary."""
import os
import zipfile

root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
out = os.path.join(root, "SW3566_Firmware_RE_20261026_delivery.zip")

exclude_prefixes = (
    "reconstructed_project/build/",
    "analysis/ghidra_project/",
    "toolchain/",
    "reconstructed_project/components/lvgl/examples/",
    "reconstructed_project/components/lvgl/demos/",
)
exclude_files = {
    "original/SW3566_v2_basic.merged.bin",
    "SW3566_Firmware_RE_20261026_delivery.zip",
}

count = 0
with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED, compresslevel=6) as archive:
    for dirpath, dirnames, filenames in os.walk(root):
        rel = os.path.relpath(dirpath, root).replace(os.sep, "/")
        if rel == ".":
            rel = ""
        dirnames[:] = [d for d in dirnames if d not in (".git", "__pycache__")]
        for name in filenames:
            path = f"{rel}/{name}" if rel else name
            if path in exclude_files or path.startswith(exclude_prefixes):
                continue
            archive.write(os.path.join(dirpath, name), path)
            count += 1

print(f"files: {count}, size: {os.path.getsize(out) / 1048576:.1f} MB")
