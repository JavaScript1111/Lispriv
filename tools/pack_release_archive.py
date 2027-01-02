#!/usr/bin/env python3
"""Pack a finished APK into a maximum-compression .tar.xz archive.

Runs right after the APK build: the signed APK (plus any `--include`
files, e.g. its .sha256) goes into one solid LZMA2 stream at xz preset
9e -- the strongest setting xz offers (`xz -9e`). The archive is then
re-opened and every entry is hashed again, so a truncated or corrupt
pack is caught in CI instead of in the release, and unpacking yields
the byte-identical APK.

Note the ceiling here: most of the APK is already at its entropy limit
(encrypted asset ciphertext is incompressible random data and the PNGs
are zlib streams), so xz -9e only shaves the remaining percent -- on a
45 MB APK, xz -9e, zstd -22 and hand-tuned LZMA2 filters all land
within a few KB of each other. A much smaller archive would require
changing what goes into the APK, which this step deliberately does not.

    python3 tools/pack_release_archive.py CubicBattle4.apk \
        --output CubicBattle4.apk.tar.xz --include CubicBattle4.apk.sha256

Unpack with:  tar -xJf CubicBattle4.apk.tar.xz
"""

from __future__ import annotations

import argparse
import hashlib
import lzma
import tarfile
import sys
from pathlib import Path

# xz -9e: maximum preset plus the extreme flag (bigger hash chain /
# match finder updates). This is the ceiling of the .xz format.
PRESET = 9 | lzma.PRESET_EXTREME


def sha256_stream(stream) -> str:
    digest = hashlib.sha256()
    while True:
        chunk = stream.read(1024 * 1024)
        if not chunk:
            return digest.hexdigest()
        digest.update(chunk)


def pack(apk: Path, archive: Path, includes: list[Path]) -> dict[str, str]:
    """Write APK + includes into `archive`; return {entry name: sha256}."""
    entries = [apk, *includes]
    hashes: dict[str, str] = {}
    for path in entries:
        with path.open("rb") as handle:
            hashes[path.name] = sha256_stream(handle)

    archive.parent.mkdir(parents=True, exist_ok=True)
    with lzma.open(archive, "wb", preset=PRESET) as compressed:
        with tarfile.open(fileobj=compressed, mode="w") as tar:
            for path in entries:
                # fixed mtime keeps the archive byte-stable for a given APK
                info = tar.gettarinfo(str(path), arcname=path.name)
                info.mtime = 0
                with path.open("rb") as handle:
                    tar.addfile(info, handle)
    return hashes


def verify(archive: Path, expected: dict[str, str]) -> None:
    """Re-read the archive and fail unless every entry matches its hash."""
    seen: set[str] = set()
    with tarfile.open(archive, "r:xz") as tar:
        for member in tar.getmembers():
            if not member.isfile():
                continue
            extracted = tar.extractfile(member)
            if extracted is None:
                raise ValueError(f"archive entry unreadable: {member.name}")
            actual = sha256_stream(extracted)
            if actual != expected.get(member.name):
                raise ValueError(f"archive entry corrupt: {member.name}")
            seen.add(member.name)
    missing = set(expected) - seen
    if missing:
        raise ValueError(f"archive is missing entries: {sorted(missing)}")


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description="Pack an APK into a maximum-compression (xz -9e) tarball."
    )
    parser.add_argument("apk", help="finished APK to pack")
    parser.add_argument(
        "--output",
        help="archive path (default: <apk>.tar.xz beside the APK)",
    )
    parser.add_argument(
        "--include",
        action="append",
        default=[],
        metavar="FILE",
        help="extra file packed beside the APK (repeatable), e.g. its .sha256",
    )
    args = parser.parse_args(argv)

    apk = Path(args.apk)
    if not apk.is_file():
        print(f"нет APK: {apk}", file=sys.stderr)
        return 2
    includes = [Path(name) for name in args.include]
    for path in includes:
        if not path.is_file():
            print(f"нет файла для архива: {path}", file=sys.stderr)
            return 2
    archive = Path(args.output) if args.output else apk.with_suffix(apk.suffix + ".tar.xz")
    if archive.resolve() == apk.resolve():
        print("архив не должен совпадать с APK", file=sys.stderr)
        return 2

    try:
        hashes = pack(apk, archive, includes)
        verify(archive, hashes)
    except (OSError, ValueError, lzma.LZMAError, tarfile.TarError) as error:
        print(f"ошибка упаковки архива: {error}", file=sys.stderr)
        return 1

    original = apk.stat().st_size
    packed = archive.stat().st_size
    percent = (packed * 100.0 / original) if original else 100.0
    print(
        f"архив: {archive} ({packed} байт, {percent:.1f}% от APK "
        f"{original} байт, xz -9e, проверка распаковкой OK)"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
