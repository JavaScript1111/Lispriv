# Agent guide — Cubic Battle 4

Read the relevant source and tests before changes. Game logic in `src/game/` and platform-independent services (saves/networking) in `src/engine/` serve the Android build. Platform code is under `src/platform/android/` and `platform/android/`. Follow existing `.inc` inclusion order and C99 conventions. Android requires Vulkan; see `README.md` for the build.

## Compatibility and safety

- Preserve existing saves, local profiles and Firebase fields. `src/engine/network/progress_file.inc`, `profile_apply.inc` and `settings_storage.inc` are sensitive: test legacy, partial and future formats, cloud/local merging and fresh-process reloads. Do not wipe unknown cloud data. Class rank slot 5 is reserved and reset; cloud rank keys omit it.
- Never commit account data, credentials, build products or local saves. Check `.gitignore`. Respect `LICENSE` and `THIRD_PARTY_NOTICES.md`.
- Combat, input, animation, audio and layout are shared across platforms. Test changes with relevant focused tests and the comprehensive game-state test; avoid replacing real assertions with weaker expectations merely to make tests pass. Headless simulations do not replace device, visual, audio or live multiplayer tests.
- Online events and Ruby Push are not fully synchronized. The chat limiter is client/process-local, not a server-side security guarantee. Preserve existing behavior unless explicitly asked to change it.
- Character naming: in Russian always write **буК** (genitive: **буКа**), never «ЭбуК»; in English always write **ebuC** (possessive: **ebuC's**), never «EbuC».

## Useful checks

Run from the repository root (use `CC=gcc` if clang is unavailable):

```
python3 tools/test_game_state.py
python3 tools/test_cloud_progress.py
python3 tools/test_settings_storage.py
python3 tools/test_button_spring.py
python3 tools/test_winter_music.py
python3 tools/test_monochrome.py
python3 tools/test_resources.py
```

Host integration tests (`tools/test_settings_storage.py`, `tools/test_cloud_progress.py`) compile the Android network code on a desktop against a local fake Firebase through the test-only transport in `tools/host_test/host_http.inc` (there is no PC build); some scenarios may need maintenance when login flows, AI or layouts change. Diagnose failures rather than suppressing them. Run relevant `tools/test_*.py` for the changed subsystem and inspect CI results. Never claim full backwards compatibility or a bug-free game based only on these checks.
