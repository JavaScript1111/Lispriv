#!/usr/bin/env python3
"""Static guardrails for the app-owned Android recorder bridge.

The Cubic Battle game (and its recording UI mirror) was removed; the Java
recorder bridge in GameActivity remains for the vertical shell, so its
source/PTS invariants are still checked here."""
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
JAVA = ROOT / "platform/android/java/com/cb4/GameActivity.java"
SERVICE = ROOT / "platform/android/java/com/cb4/RecordingService.java"
MANIFEST = ROOT / "platform/android/AndroidManifest.xml"
SHELL = ROOT / "src/game/game.c"


def require(text: str, fragment: str, label: str) -> None:
    if fragment not in text:
        raise AssertionError(f"{label}: missing {fragment!r}")


def forbid(text: str, fragment: str, label: str) -> None:
    if fragment in text:
        raise AssertionError(f"{label}: forbidden {fragment!r}")


def main() -> int:
    java = JAVA.read_text(encoding="utf-8")
    manifest = MANIFEST.read_text(encoding="utf-8")
    shell = SHELL.read_text(encoding="utf-8")

    # no android display-capture consent, mirrored display, or projection service.
    for token in ("MediaProjection", "createScreenCaptureIntent", "VirtualDisplay"):
        forbid(java, token, "GameActivity")
    forbid(manifest, "FOREGROUND_SERVICE_MEDIA_PROJECTION", "AndroidManifest")
    forbid(manifest, "RecordingService", "AndroidManifest")
    if SERVICE.exists():
        raise AssertionError("obsolete RecordingService.java still exists")

    # frames originate in the app window and receive explicit monotonic encoder pts.
    require(java, "PixelCopy.request(getWindow()", "GameActivity")
    require(java, "EGLExt.eglPresentationTimeANDROID", "GameActivity")
    require(java, "copyFrameToRecorder(System.nanoTime())", "GameActivity")
    require(java, "RECORDING_FRAME_NS", "GameActivity")

    # the vertical shell never hides its UI behind a recording clean-view.
    forbid(shell, "recording_clean_view", "vertical shell")
    forbid(shell, "ds_recording_controls", "vertical shell")

    print("Android recorder: app-owned source, monotonic PTS OK")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
