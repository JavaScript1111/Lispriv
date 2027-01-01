#!/usr/bin/env python3
"""Checks the kept assets, the vertical shell manifest, icons and Firebase config."""

from __future__ import annotations

import json
import re
import sys
import wave
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def header_secret(prefix: str) -> str:
    """Rebuilds a secret from the pieces in engine/network.h (every byte xored)."""
    text = (ROOT / "src" / "engine" / "network.h").read_text(encoding="utf-8")
    mask = int(re.search(r"#define\s+NET_SECRET_XOR\s+0x([0-9a-fA-F]+)", text).group(1), 16)
    parts = []
    index = 0
    while True:
        chunk = re.search(r'#define\s+%s_%d\s+"((?:\\[0-7]{3})*)"' % (prefix, index), text)
        if not chunk:
            break
        parts.append("".join(chr(int(octet, 8) ^ mask) for octet in re.findall(r"\\([0-7]{3})", chunk.group(1))))
        index += 1
    assert index >= 2, f"network.h has no secret chunks for {prefix}"
    return "".join(parts)


def body_keys(name: str) -> set[str]:
    text = (ROOT / "src" / "engine" / "network" / name).read_text(encoding="utf-8")
    return set(re.findall(r'\\"([a-z0-9_]+)\\":', text))


def declared(node: dict) -> set[str]:
    return {key for key in node if not key.startswith((".", "$"))}


def check_firebase_rules() -> None:
    """horror-game1 rules are open on purpose: root read/write are true, so
    first-run account creation (users/<nick>) works without Firebase Auth."""
    rules = json.loads((ROOT / "firebase.rules.json").read_text(encoding="utf-8"))["rules"]
    assert rules.get(".read") is True, "root .read must stay true (open horror-game1 rules)"
    assert rules.get(".write") is True, "root .write must stay true (open horror-game1 rules)"
    header = (ROOT / "src" / "engine" / "network.h").read_text(encoding="utf-8")
    assert "horror-game1-default-rtdb.firebaseio.com" in header, \
        "NET_FIREBASE_URL must point at the horror-game1 database"


def check_write_secret() -> None:
    """The sealed-write secrets keep their format and never leak into the
    (now open) database rules. Engine sealing itself is unchanged."""
    write_secret = header_secret("NET_WRITE_SECRET")
    pass_secret = header_secret("NET_PASS_SECRET")
    for name, secret in (("write", write_secret), ("password", pass_secret)):
        assert len(secret) == 32, f"Secret {name} is too short: {len(secret)} characters"
        assert secret.isascii() and secret.isalnum(), f"Secret {name} must be letters and digits"
    assert write_secret != pass_secret, "The write secret and the password tail must differ"
    rules_text = (ROOT / "firebase.rules.json").read_text(encoding="utf-8")
    assert write_secret not in rules_text and pass_secret not in rules_text, \
        "A sealing secret must not appear in the database rules"
    net = ROOT / "src" / "engine" / "network"
    assert "write_secret.inc" in (ROOT / "src" / "engine" / "network.c").read_text(encoding="utf-8")
    for name, expected in (("cloud_patch.inc", 1), ("room_sync.inc", 2),
                           ("auth_session.inc", 1), ("leaderboard.inc", 1)):
        text = (net / name).read_text(encoding="utf-8")
        assert text.count("net_seal_body(") == expected, f"{name}: the write body is not sealed with the secret"


def check_assets() -> None:
    """Kept assets, the vertical manifest, and the generated launcher icons.

    The Cubic Battle game code is gone; assets remain in the repository for
    the shell/engine (fonts, shaders) and possible future feed media."""
    required = (
        ROOT / "assets" / "textures" / "astra_xastra_card.png",
        ROOT / "assets" / "audio" / "tracks" / "lobby.wav",
        ROOT / "assets" / "audio" / "tracks" / "calm.wav",
        ROOT / "assets" / "audio" / "tracks" / "winter_lobby.wav",
        ROOT / "assets" / "audio" / "tracks" / "ambient_lobby.wav",
        ROOT / "assets" / "audio" / "tracks" / "ambient_winter.wav",
        ROOT / "assets" / "audio" / "tracks" / "Eclipse Of Two.wav",
        ROOT / "assets" / "audio" / "sfx" / "punch.wav",
        ROOT / "assets" / "hack" / "h4c4k0r.bin",
        ROOT / "assets" / "fonts" / "ComicRelief-Regular.ttf",
        ROOT / "assets" / "fonts" / "SorbonneZirkular.ttf",
        ROOT / "assets" / "fonts" / "SorbonneZirkular-LICENSE.txt",
        ROOT / "assets" / "shaders" / "sprite.vert",
        ROOT / "assets" / "shaders" / "solid.frag",
        ROOT / "assets" / "shaders" / "image.frag",
        ROOT / "assets" / "shaders" / "tint.frag",
    )
    for asset in required:
        assert asset.is_file(), f"Missing asset: {asset.relative_to(ROOT)}"
    assert not list((ROOT / "assets" / "textures").glob("super_*.png")), \
        "Ability pads must not ship image icons"

    mixer = (ROOT / "src" / "engine" / "audio" / "decode_mixer.inc").read_text(encoding="utf-8")
    sound_slots = re.search(r"#define\s+SND_MAX_SOUNDS\s+(\d+)", mixer)
    assert sound_slots and int(sound_slots.group(1)) >= 24, \
        "The audio mixer has too few slots"

    manifest = (ROOT / "platform" / "android" / "AndroidManifest.xml").read_text(encoding="utf-8")
    workflow = (ROOT / ".github" / "workflows" / "main.yml").read_text(encoding="utf-8")
    assert 'android:versionCode="4"' in manifest and 'android:versionName="1.3"' in manifest, \
        "The Android package should advertise version 1.3 (version code 4)"
    assert 'android:screenOrientation="portrait"' in manifest, \
        "The app is vertical-only: the activity must lock portrait orientation"
    assert ":app:bundleRelease" not in workflow and "CubicBattle4.aab" not in workflow, \
        "The Android workflow should publish APK only, without building an App Bundle"
    assert "build_pc" not in workflow and "build/pc/CubicBattle4.exe" not in workflow, \
        "The workflow must not build a PC executable (the release step only purges retired exe assets)"
    assert 'android:windowLayoutInDisplayCutoutMode="shortEdges"' in manifest, \
        "The Android activity must draw through a front-camera cutout"

    ui_fx_source = (ROOT / "src" / "game" / "cpp" / "ui_fx.cpp").read_text(encoding="utf-8")
    assert "kTopShade = 1.16f" in ui_fx_source and "kBottomShade = 0.84f" in ui_fx_source, \
        "The gradient button shading constants changed unexpectedly"

    # launcher icons generated by tools/gen_app_icon.py (pure-Python PNGs)
    sys.path.insert(0, str(ROOT / "tools"))
    import gen_app_icon

    for density, size in gen_app_icon.SIZES.items():
        icon = ROOT / "platform" / "android" / "res" / density / "ic_launcher.png"
        assert icon.is_file(), f"Missing launcher icon: {icon.relative_to(ROOT)}"
        data = icon.read_bytes()
        assert data[:8] == b"\x89PNG\r\n\x1a\n", f"{icon}: not a PNG"
        width = int.from_bytes(data[16:20], "big")
        height = int.from_bytes(data[20:24], "big")
        assert (width, height) == (size, size), f"{icon}: expected {size}x{size}, got {width}x{height}"


def check_port_layout() -> None:
    assert not list(ROOT.rglob("*.ds")), "Old language sources are left in the C port"
    assert not (ROOT / "game").exists(), "The old game directory must not be used"
    assert not (ROOT / "native").exists(), "The old native directory must not be used"
    required = (
        ROOT / "src" / "game",
        ROOT / "src" / "engine",
        ROOT / "src" / "platform" / "android",
        ROOT / "assets" / "textures",
        ROOT / "assets" / "audio",
        ROOT / "assets" / "fonts",
        ROOT / "assets" / "shaders",
        ROOT / "platform" / "android",
    )
    for directory in required:
        assert directory.is_dir(), f"Missing project directory: {directory.relative_to(ROOT)}"

    old_prefix = "ds" + "_fn_"
    for source in (ROOT / "src" / "game").rglob("*.inc"):
        assert old_prefix not in source.read_text(encoding="utf-8"), source
    # the Cubic Battle game itself was removed: only the vertical shell
    # (game.c/game.h) and the shared gradient-button helper may remain.
    assert (ROOT / "src" / "game" / "game.c").is_file()
    assert not (ROOT / "src" / "game" / "combat").exists(), "game combat code must stay removed"
    assert not (ROOT / "src" / "game" / "ui").exists(), "game ui code must stay removed"


def check_audio_rights() -> None:
    """Generated WAVs are attributed; the user-supplied shout stays explicitly unverified."""

    sys.path.insert(0, str(ROOT / "tools"))
    import audio_rights

    files = sorted((ROOT / "assets" / "audio").rglob("*.wav"))
    assert files, "No audio files found"
    for path in files:
        info = audio_rights.read_info(path)
        name = path.relative_to(ROOT).as_posix()
        if path.name == "calm.wav":
            assert info.get("IART") == audio_rights.USER_CALM_ARTIST, f"{name}: missing user-provided attribution"
            assert info.get("ICOP") == audio_rights.USER_CALM_COPYRIGHT, f"{name}: rights status must not be overstated"
            assert info.get("ICMT") == audio_rights.USER_CALM_ORIGIN, f"{name}: missing source/permission caveat"
            assert info.get("INAM") == "calm", f"{name}: incorrect track name"
            continue
        if path.name == "azum_meme_dash.wav":
            assert info.get("IART") == audio_rights.USER_MEME_DASH_ARTIST, f"{name}: missing user-provided attribution"
            assert info.get("ICOP") == audio_rights.USER_MEME_DASH_COPYRIGHT, f"{name}: rights status must not be overstated"
            assert info.get("ICMT") == audio_rights.USER_MEME_DASH_ORIGIN, f"{name}: missing source/permission caveat"
            assert info.get("INAM") == "azum_meme_dash", f"{name}: incorrect track name"
            continue
        if path.name == "Eclipse Of Two.wav":
            assert info.get("ICOP") == audio_rights.ECLIPSE_COPYRIGHT, f"{name}: wrong Eclipse copyright notice"
            assert info.get("IART") == audio_rights.ECLIPSE_RIGHTS_HOLDER_LATIN, f"{name}: wrong Eclipse author"
        else:
            assert info.get("ICOP") == audio_rights.COPYRIGHT, f"{name}: no project copyright notice"
            assert info.get("IART") == audio_rights.RIGHTS_HOLDER_LATIN, f"{name}: wrong author"
        assert info.get("INAM"), f"{name}: no track name"
        assert info.get("ISFT", "").startswith("tools/"), f"{name}: no generator recorded"
        assert "third-party" in info.get("ICMT", ""), f"{name}: the notice must state the sound is original"

    # a leaked recording would be the one thing the notice cannot cover.
    for pattern in ("*.mp3", "*.m4a", "*.ogg", "*.flac", "*.aac"):
        stray = sorted((ROOT / "assets").rglob(pattern)) + sorted(ROOT.glob(pattern))
        assert not stray, f"Third-party audio in the repository: {[p.name for p in stray]}"



def check_disco_loops() -> None:
    """The disco soundtrack lives in disco/ and must stay a real, loopable set."""
    import subprocess
    result = subprocess.run(
        [sys.executable, str(ROOT / "tools" / "test_disco_loops.py")],
        capture_output=True, text=True,
    )
    assert result.returncode == 0, f"Disco loops failed the check:\n{result.stderr}{result.stdout}"


def main() -> int:
    check_port_layout()
    check_assets()
    check_firebase_rules()
    check_write_secret()
    check_audio_rights()
    # the rules check depends on a migrated live database, so it is reported but
    # never hides the other problems (and never blocks the disco soundtrack).
    try:
        check_disco_loops()
    except AssertionError as error:
        raise AssertionError(f"Disco loops failed the check: {error}") from error
    print("Assets and network schema: ok")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
