## RU

**HorrorTok** — вертикальный Android-каркас без игры: экран входа и
TikTok-подобная лента-заглушка. Игра Cubic Battle полностью вырезана из
кода; остались движок (`src/engine`), Android-платформа и минимальная
оболочка (`src/game/game.c`).

- Ориентация только **вертикальная** (`android:screenOrientation="portrait"`)
- Минимум: Android 8, цель: Android 15, требуется Vulkan 1.0
- База: Firebase Realtime Database проекта **horror-game1**
  (`horror-game1-default-rtdb`) — см. [FIREBASE.md](FIREBASE.md)

### Аккаунт

На экране входа ник и пароль, одна кнопка **«Создать аккаунт / Войти»**:
при первом входе аккаунт создаётся в базе (`users/<nick>`), дальше — вход
по паролю. Правила базы открыты намеренно (`.read`/`.write` = `true` в
корне), а ключа Firebase Auth нет (`NET_FIREBASE_KEY` пуст), поэтому
аккаунты живут обычными записями Realtime Database. В такую базу нельзя
класть секреты: прочитать её может любой.

### Иконки

Иконки лаунчера рисуются чистым Python в PNG (без Pillow) и лежат в
`platform/android/res/mipmap-*/ic_launcher.png`:

```
python3 tools/gen_app_icon.py
```

### Установка APK

Сразу после сборки APK пакуется в архив максимального сжатия
(`xz -9e`): `CubicBattle4-<коммит>.tar.xz` внутри релиза `latest-build`,
рядом лежат сам `CubicBattle4-<коммит>.apk` и `.sha256` к ним обоим.
Внутри архива — APK и его контрольная сумма; распаковка даёт
байт-в-байт тот же APK. Архив жмётся на максимуме xz (`-9e`), но
весит почти как сам APK: внутри в основном зашифрованные ассеты
(случайный шум, не жмётся) и уже сжатые PNG — это потолок энтропии. Распаковка:

    tar -xJf CubicBattle4-<коммит>.tar.xz
    python3 tools/check_apk.py CubicBattle4.apk

Проверка целостности скачанного APK:

    python3 tools/check_apk.py CubicBattle4.apk

### Проверки

```
CC=gcc python3 tools/test_vertical_shell.py
CC=gcc python3 tools/test_cloud_progress.py
CC=gcc python3 tools/test_settings_storage.py
python3 tools/test_resources.py
python3 tools/test_release_archive.py
```

### Веб-панель админа

В репозитории остался [index.html](index.html) — страница очистки
Firebase (точечное удаление выбранных узлов). Сборка не нужна: откройте
файл в браузере и введите адрес базы `horror-game1-default-rtdb`.

### Лицензия

Copyright (C) 2026 Дима Густенёв. Все права защищены — см. [LICENSE](LICENSE).

## EN

**HorrorTok** — a vertical-only Android shell with no game: a login screen
and a TikTok-style feed placeholder. The Cubic Battle game code was
removed entirely; the engine (`src/engine`), the Android platform layer
and the minimal shell (`src/game/game.c`) remain.

- **Portrait orientation only** (`android:screenOrientation="portrait"`)
- Minimum: Android 8, target: Android 15, requires Vulkan 1.0
- Database: Firebase Realtime Database project **horror-game1**
  (`horror-game1-default-rtdb`) — see [FIREBASE.md](FIREBASE.md)

### Account

The login screen takes a nick and a password with one **"Create account /
Log in"** button: the first sign-in creates the account in the database
(`users/<nick>`), later ones sign in with the password. The database rules
are open on purpose (root `.read`/`.write` are `true`) and there is no
Firebase Auth key (`NET_FIREBASE_KEY` is empty), so accounts are plain
Realtime Database records. Never store secrets in such a database: anyone
can read it.

### Icons

Launcher icons are drawn as PNG by pure Python (no Pillow) into
`platform/android/res/mipmap-*/ic_launcher.png`:

```
python3 tools/gen_app_icon.py
```

### Install

Right after the build the APK is packed into a maximum-compression
archive (`xz -9e`): `CubicBattle4-<sha>.tar.xz` in the `latest-build`
release, next to the plain APK and `.sha256` files for both. Inside the
archive: the APK and its checksum; unpacking yields the byte-identical
APK. The archive is packed at the xz `-9e` ceiling but weighs almost
the same as the APK itself: its contents are mostly encrypted assets
(incompressible random data) and already-compressed PNGs. Unpack with:

    tar -xJf CubicBattle4-<sha>.tar.xz
    python3 tools/check_apk.py CubicBattle4.apk

### Checks

```
CC=gcc python3 tools/test_vertical_shell.py
CC=gcc python3 tools/test_cloud_progress.py
CC=gcc python3 tools/test_settings_storage.py
python3 tools/test_resources.py
python3 tools/test_release_archive.py
```

### License

Copyright (C) 2026 Дима Густенёв. All rights reserved — see [LICENSE](LICENSE).
