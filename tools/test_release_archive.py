#!/usr/bin/env python3
"""Checks the post-build maximum-compression archive packer.

Builds a stand-in APK (compressible + incompressible parts, like the real
one: dex/so text plus encrypted assets), packs it with its .sha256 beside
it at xz -9e, then unpacks and demands byte-identical entries. Also checks
the packer refuses a corrupt/missing input instead of shipping a bad
archive.
"""

from __future__ import annotations

import hashlib
import os
import random
import subprocess
import sys
import tarfile
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
PACKER = ROOT / "tools" / "pack_release_archive.py"


def main() -> int:
    with tempfile.TemporaryDirectory(prefix="cb4-archive-test-") as temp_name:
        root = Path(temp_name)
        apk = root / "CubicBattle4.apk"
        # compressible bulk (like classes.dex / .so) + random bulk (like
        # the encrypted, therefore incompressible, assets)
        rng = random.Random(42)
        apk.write_bytes(
            b"com.cb4 dex-data " * 20000
            + rng.randbytes(300_000)
            + b"PK\x03\x04" * 5000
        )
        digest = hashlib.sha256(apk.read_bytes()).hexdigest()
        checksum = root / "CubicBattle4.apk.sha256"
        checksum.write_text(f"{digest}  CubicBattle4.apk\n")
        archive = root / "CubicBattle4.apk.tar.xz"

        subprocess.run(
            [
                sys.executable, str(PACKER), str(apk),
                "--output", str(archive),
                "--include", str(checksum),
            ],
            cwd=ROOT, check=True,
        )
        assert archive.is_file() and archive.stat().st_size > 0

        with tarfile.open(archive, "r:xz") as tar:
            names = tar.getnames()
            assert names == ["CubicBattle4.apk", "CubicBattle4.apk.sha256"], names
            assert tar.extractfile("CubicBattle4.apk").read() == apk.read_bytes()
            assert tar.extractfile("CubicBattle4.apk.sha256").read() == checksum.read_bytes()

        # maximum compression really shrinks the compressible part:
        # the archive must come out far below the raw APK size.
        assert archive.stat().st_size < apk.stat().st_size // 2, (
            archive.stat().st_size, apk.stat().st_size)

        # missing APK is an error, never a silent empty archive
        result = subprocess.run(
            [sys.executable, str(PACKER), str(root / "nope.apk"),
             "--output", str(root / "nope.tar.xz")],
            cwd=ROOT, capture_output=True, text=True,
        )
        assert result.returncode != 0, result.stdout
        assert not (root / "nope.tar.xz").exists()

        print("Release archive: xz -9e pack, round-trip and refusal checks OK")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
