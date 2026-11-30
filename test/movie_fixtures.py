#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Generate synthetic, ROM-free MPEG fixtures; requires ffmpeg."""
from pathlib import Path
import shutil
import subprocess
import sys

if not shutil.which("ffmpeg"):
    sys.exit(77)
root = Path(sys.argv[1]); root.mkdir(parents=True, exist_ok=True)
for name, codec, size, sound in [("valid", "mpeg1video", "320x240", True),
        ("silent", "mpeg1video", "320x240", False),
        ("mpeg2", "mpeg2video", "320x240", True),
        ("large", "mpeg1video", "1440x800", False)]:
    cmd = ["ffmpeg", "-hide_banner", "-loglevel", "error", "-y", "-f", "lavfi", "-i",
           f"color=red:size={size}:rate=30:duration=1.2"]
    if sound:
        cmd += ["-f", "lavfi", "-i", "sine=frequency=440:sample_rate=44100:duration=1.2"]
    cmd += ["-c:v", codec, "-q:v", "4", "-c:a", "mp2", "-b:a", "128k", "-ac", "2",
            "-shortest", "-f", "mpeg", str(root / (name + ".mpg"))]
    subprocess.run(cmd, check=True)
(root / "fake.mpg").write_bytes(b"\x00\x00\x00\x18ftypmp42" + b"x" * 1024)
(root / "truncated.mpg").write_bytes((root / "valid.mpg").read_bytes()[:20])
(root / "CUTSCENES").mkdir(exist_ok=True)
shutil.copyfile(root / "valid.mpg", root / "CUTSCENES/teste.mpg")
