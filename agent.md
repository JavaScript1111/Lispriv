# Agent guide — HorrorTok (vertical shell)

Read the relevant source and tests before changes. There is no game any
more: `src/game/game.c` is a small vertical-only shell (login/account
screen + TikTok-style feed placeholder) drawn through the shared engine in
`src/engine/`. Platform code is under `src/platform/android/` and
`platform/android/`. Follow existing `.inc` inclusion order and C99
conventions. The activity is locked to portrait (`android:screenOrientation=
"portrait"`); Android requires Vulkan for the renderer.

## Firebase (horror-game1)

- Endpoint: `https://horror-game1-default-rtdb.firebaseio.com`
  (`NET_FIREBASE_URL` in `src/engine/network.h`).
- `firebase.rules.json` is open on purpose (root `.read`/`.write` are
  `true`), and `NET_FIREBASE_KEY` is empty, so `net_auth` uses plain RTDB
  records under `users/<nick>` and creates the account on first login.
  Anyone can read/write that database — never store secrets in it.
- `src/engine/network/progress_file.inc`, `profile_apply.inc` and
  `settings_storage.inc` are sensitive: test legacy, partial and future
  formats, cloud/local merging and fresh-process reloads. Do not wipe
  unknown cloud data.
- Never commit account data, credentials, build products or local saves.
  Check `.gitignore`. Respect `LICENSE` and `THIRD_PARTY_NOTICES.md`.

## Useful checks

Run from the repository root (use `CC=gcc` if clang is unavailable):

```
python3 tools/test_vertical_shell.py
python3 tools/test_cloud_progress.py
python3 tools/test_settings_storage.py
python3 tools/test_resources.py
python3 tools/test_asset_encryption.py
```

Host integration tests (`tools/test_settings_storage.py`,
`tools/test_cloud_progress.py`) compile the Android network code on a
desktop against a local fake Firebase through the test-only transport in
`tools/host_test/host_http.inc` (there is no PC build). Diagnose failures
rather than suppressing them. Run relevant `tools/test_*.py` for the
changed subsystem and inspect CI results.
