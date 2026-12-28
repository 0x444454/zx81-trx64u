#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Prepare an isolated, verified build copy of SDK 0.6.3 for the ZX81 menu and scaling.
The patch affects menuctl.cc and video.cc, recompiled per core.
The original SDK (including its binary archives and public ABI) is untouched.
"""
import fcntl
import hashlib
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
PATCH = HERE / "sdk-0.6.3-lock-dim.patch"
SOURCE = "base/src/coreapp/src/menuctl.cc"
SIM = "menusim/coreapp/src/menuctl.cc"
ORIGINAL = "ffbc16580e592cd2cedb51798ca867beedd51a6387b3579f6a7c00fd48f6bed3"
PATCHED = "49c1cf2a20421955da0588c07dd3726ef48f4bbb0a01268662b14da0c0053c24"
VIDEO = "base/src/coreapp/src/video.cc"
VIDEO_SIM = "menusim/coreapp/src/video.cc"
VIDEO_ORIGINAL = "b2c243547791d3958b664613b57b87e5c138b082aab2ba1dddf9dfae404e8a25"
VIDEO_PATCHED = "88f31c3ba5a3f3b08c5e5edad79ea3245770ff3479f39049fb14f7b1c42818a1"
SOURCES = ((SOURCE, SIM, ORIGINAL, PATCHED),
           (VIDEO, VIDEO_SIM, VIDEO_ORIGINAL, VIDEO_PATCHED))


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def prepare(sdk):
    version = dict(line.split(" ", 1) for line in (sdk / "VERSION").read_text().splitlines())
    pin = dict(line.strip().split("=", 1) for line in (ROOT / "sdk.pin").read_text().splitlines()
               if line.strip() and not line.lstrip().startswith("#"))
    if (version.get("sdk"), version.get("commit")) != ("0.6.3", "3b30599c"):
        raise ValueError("ZX81 menu patch requires SDK 0.6.3 (commit 3b30599c)")
    if sha(sdk / "lib/libtrxbase.a") != pin["base_archive_sha256"]:
        raise ValueError("SDK base archive differs from sdk.pin")
    sized = (sdk / "base/SIZED.txt").read_text().splitlines()
    for source, sim, original, patched in SOURCES:
        if sha(sdk / source) != original:
            raise ValueError(f"SDK source differs from pinned release: {source}")
        if source[5:] not in sized:
            raise ValueError(f"SDK does not recompile per core: {source}")
    digest = hashlib.sha256(PATCH.read_bytes() + (sdk / "VERSION").read_bytes()).hexdigest()
    dest = ROOT / ".sdk" / ("zx81-lock-dim-" + digest[:16])
    if dest.exists():
        if (sha(dest / "lib/libtrxbase.a") != pin["base_archive_sha256"] or
                any(sha(dest / source) != patched or
                    ((dest / sim).is_file() and sha(dest / sim) != patched)
                    for source, sim, original, patched in SOURCES)):
            raise ValueError(f"Prepared SDK was modified; remove {dest} and retry")
        return dest
    temp = Path(tempfile.mkdtemp(prefix="zx81-sdk-", dir=dest.parent))
    try:
        shutil.copytree(sdk, temp, dirs_exist_ok=True)
        subprocess.run(["git", "apply", "--check", str(PATCH)], cwd=temp, check=True)
        subprocess.run(["git", "apply", str(PATCH)], cwd=temp, check=True)
        for source, sim, original, patched in SOURCES:
            if sha(temp / source) != patched:
                raise ValueError(f"Patched SDK source failed verification: {source}")
            if (temp / sim).is_file():
                shutil.copy2(temp / source, temp / sim)
        temp.rename(dest)
        print("ZX81: prepared SDK menu and borderless scaling fixes", file=sys.stderr)
    finally:
        if temp.exists():
            shutil.rmtree(temp)
    return dest


if __name__ == "__main__":
    try:
        if len(sys.argv) != 2:
            raise ValueError("usage: prepare_sdk.py ORIGINAL_SDK_DIRECTORY")
        (ROOT / ".sdk").mkdir(exist_ok=True)
        with (ROOT / ".sdk/zx81-prepare.lock").open("w") as lock:
            fcntl.flock(lock, fcntl.LOCK_EX)
            print(prepare(Path(sys.argv[1]).resolve()))
    except (OSError, ValueError, subprocess.CalledProcessError) as e:
        sys.exit(f"ZX81 SDK preparation failed: {e}")
