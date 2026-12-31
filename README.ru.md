<p align="center">
  <img src="docs/images/app-icon.svg" alt="Значок MHGUXX-Relink" width="128">
  &nbsp;
  <img src="docs/images/logo.webp" alt="MHGUXX-Relink" width="560">
</p>

<p align="center"><a href="README.md">简体中文</a> · <a href="README.en.md">English</a> · <a href="README.ja.md">日本語</a> · <a href="README.ko.md">한국어</a> · <a href="README.es.md">Español</a> · <a href="README.fr.md">Français</a> · <a href="README.de.md">Deutsch</a> · <b>Русский</b></p>

<p align="center">
  <img src="https://img.shields.io/badge/builds-netdisk%20only-c58a2e?style=flat-square&labelColor=1d1e22" alt="Готовые сборки распространяются через netdisk">
  <a href="LICENSE"><img src="https://img.shields.io/github/license/MHRelink/MHGUXX-Relink?style=flat-square&labelColor=1d1e22&color=c58a2e" alt="Лицензия: MulanPSL-2.0"></a>
  <a href="https://github.com/MHRelink/MHGUXX-Relink/stargazers"><img src="https://img.shields.io/github/stars/MHRelink/MHGUXX-Relink?style=flat-square&label=stars&labelColor=1d1e22&color=c58a2e" alt="Звёзды GitHub"></a>
</p>

# MHGUXX-Relink

Нативная среда рекомпиляции **Monster Hunter** для Nintendo Switch.

Один и тот же **MHGUXX-Relink** запускает **Monster Hunter Generations Ultimate** (Switch 1.4.0) и **Monster Hunter XX** (Switch 1.5.1): настольная программа и приложение Android сначала показывают выбор игры, затем запускают нужную среду. 32-битный ARM-код игры статически рекомпилируется в C; системные сервисы Switch и графический API NVN переписаны на стороне хоста, рендеринг выполняется через Vulkan.

Работает в **Windows, Linux, Android и HarmonyOS**; в HarmonyOS пока поддерживается только MHGU, также поддерживается HarmonyOS PC (2in1 / x86_64).

> **Проект не содержит игровых файлов.** Вам нужна собственная копия игры и самостоятельное извлечение файлов; проект не объясняет, как их получить, и не предоставляет файлы, ключи или ссылки.

При обнаружении ошибки приложите `log.txt` к [issue](https://github.com/MHRelink/MHGUXX-Relink/issues/new/choose). Общий лаунчер MHGU/MHXX описан в [docs/SHARED-LAUNCHER.md](docs/SHARED-LAUNCHER.md).

## Возможности

<a id="кроссплей-с-эмуляторами-экспериментально"></a>

- **Графика**: разрешение и суперсэмплинг, MSAA, FXAA, апскейлинг FSR 3.1, HDR, VSync, увеличенная дальность прорисовки, произвольные широкоформатные пропорции и параметры HUD для ultra-wide.
- **Частота кадров**: 30–240 fps, с исправлениями типичных для эмуляторов ошибок игры на высокой частоте.
- **Управление**: почти любые геймпады SDL, нативные клавиатура и мышь, датчики движения (гироскоп), переназначение клавиш/действий и подсказки кнопок Xbox / PlayStation / Switch / клавиатура-мышь.
- **Сенсорное управление (Android / HarmonyOS)**: экранные стики, прямой поворот камеры перетаскиванием, режим нажатия/удержания для каждой кнопки, комбинированные кнопки, жесты для искусств и панели предметов, захват монстра, 32 набора значков и локализованный редактор раскладки. См. [docs/TOUCH-CONTROLS.md](docs/TOUCH-CONTROLS.md).
- **Сетевая игра**: онлайн-хабы через «Локальную связь», комнаты с модами и без, экспериментальный кроссплей, Mid-join, экспериментальный Late join, голосовой чат, компенсация задержки и федеративные серверы MHGF v3. См. [docs/MIDJOIN.md](docs/MIDJOIN.md) и [docs/FEDERATION.md](docs/FEDERATION.md).
- **Облачные сохранения (MHGU CLOUD)**: резервное копирование/восстановление через WebDAV JianguoYun (Nutstore), локальные ZIP-архивы и двусторонняя конвертация сохранений MHGU ↔ 3DS MHXX. См. [cloud/README.md](cloud/README.md).
- **Моды**: моды данных romfs/exefs, плагины Forge и **Runtime Mods** (Lua / WASM / нативные, со встроенным реестром оружия, стилей, искусств, монстров, квестов и карт) могут сосуществовать. См. [Моды](#моды).
- **Удобства**: меню настроек F1 (режим стримера, HD-текстуры, свои драйверы Android, облачные сохранения), ускорение роликов, Discord Rich Presence, ограничение FPS в фоне, уведомление об обновлениях и Pause/Suspend.

Сравнение с включённой средой MHXX: [docs/XX-PORT-PARITY.md](docs/XX-PORT-PARITY.md).

## Системные требования

- **Windows**: 64-битная Windows 7 или новее.
- **Linux**: 64-бит, glibc 2.39+ (проверено на Ubuntu 24.04, Linux Mint 22, Debian 13, SteamOS 3.7, Arch, Fedora 40).
- **CPU**: поддержка SSE4.2 (Intel Core i3/i5/i7 1-го поколения или новее, AMD FX/Ryzen или новее).
- **GPU**: Vulkan 1.2, не менее 1 ГБ видеопамяти (2016 года или новее).
- **ОЗУ**: 4 ГБ.
- **Android / HarmonyOS**: 64-битный ARM, Vulkan 1.1; Android 10+ или HarmonyOS NEXT; геймпад или сенсорное управление.
- **Файлы игры**: ваша копия Monster Hunter Generations Ultimate 1.4.0 (Title ID `0100770008DD8000`, build ID `main` начинается с `FB08F1D20FD1204F`) или Monster Hunter XX 1.5.1.

Для macOS см. форк сообщества: [mhvuze/MHGURecomp](https://github.com/mhvuze/MHGURecomp/releases).

## Установка

**В репозитории только исходный код.** Официальные сборки (Windows, Linux, Android, телефоны HarmonyOS) распространяются через netdisk сообщества; предварительные сборки могут публиковаться в GitHub Releases с исходниками и артефактами (см. ассеты релиза).

1. Скачайте и распакуйте сборку (или соберите из исходников).
2. Поместите папки `exefs` и `romfs`, извлечённые из вашей игры, в `data/` (`exefs` из обновления, `romfs` из базовой игры с наложенным обновлением):

   ```
   MHGUXX-Relink/
     mhguxx-relink.exe
     mhgugame.dll
     data/
       exefs/
       romfs/
   ```

   Тот же запуск может установить файлы игры напрямую: `--install-game ...` / `--install-update ...` / `--install-keys ...` ([docs/GAME-INSTALL.md](docs/GAME-INSTALL.md)).
3. Запустите `mhguxx-relink.exe` (`./mhguxx-relink` в Linux). В Android установите APK, в HarmonyOS — HAP.

Полезные пути:

| Что | Где |
| --- | --- |
| Настройки | `mhguxx-relink.ini` (удаление сбрасывает настройки) |
| Сохранения | `%APPDATA%\MHGUXX-Relink\save\` (Linux: `~/.local/share/MHGUXX-Relink/save/`) или Save folder из настроек |
| Журнал | `log.txt` (прикладывайте к отчётам об ошибках) |
| Скриншоты | `shots\` (F12) |
| Моды / движковые модули / читы | `mods\` / `engine_modules\` / `cheats\` |

Сборка, установка и подпись для Android, телефонов HarmonyOS и HarmonyOS PC: [docs/PORT-OHOS-MIGRATION.md](docs/PORT-OHOS-MIGRATION.md), [docs/PARITY-ANDROID-OHOS.md](docs/PARITY-ANDROID-OHOS.md).

## Управление и настройки

- Геймпады работают сразу (SDL); при нескольких подключённых нажмите кнопку на нужном.
- Клавиатура и мышь по умолчанию: `WASD` — движение, мышь — камера, ЛКМ/ПКМ — X/A, Space или `R`/средняя кнопка — B/Y, колесо меняет предметы, `Q/E` и `Tab/T` — L/R и ZL/ZR, стрелки — крестовина.
- Полезные клавиши: `F1` открывает настройки (также `Plus`+`Minus`), `F11`/`Alt+Enter` — окно/полный экран, `F12` — скриншот, `Pause` — пауза вне сети.
- Все настройки также описаны в `mhguxx-relink.ini`. См. [docs/SETTINGS_UI.md](docs/SETTINGS_UI.md) и [docs/GAME-ACTIONS.md](docs/GAME-ACTIONS.md).

## Моды

Моды размещаются в `mods/` (моды данных romfs, патчи `.pchtxt`/`.ips`, старые модули `subsdk`, плагины Forge `.nro`) и `runtime_mods/` (Runtime Mods, загружаются автоматически на всех платформах без `enabled.txt`):

- **Плагины Forge**: встроенный загрузчик запускает `.nro` из `romfs/nativeNX/plugins/`; `Insert` открывает меню Forge (переназначается в F1).
- **Runtime Mods (RM API)**: LuaJIT / Lua 5.4, WASM (WAMR) и нативные моды с хуками, событиями, UI/HUD, вводом, сохранениями, сетью, регистрацией контента, контроллерами, монстрами, квестами и своими оружием/стилями/искусствами. Все три бэкенда используют встроенный реестр и сосуществуют со старым контентом Forge/SDK.
  - Документация: [Справочник RM API](docs/RUNTIME-MODS-API.md) · [Руководство по созданию](docs/RUNTIME-MODS-GUIDE.md) · [SDK и примеры](sdk/runtime-mod/README.md) · [Контроллеры монстров](docs/RUNTIME-MODS-MONSTERS.md)
  - Инструменты: [MHGUXX-RM-Tools](https://github.com/MHRelink/MHGUXX-RM-Tools) (шаблоны, проверки, упаковка, релизы/подпись и настольная программа RM Workbench)
- **Движковые модули**: нативные программы, расширяющие порт (например, апскейлер), кладутся в `engine_modules/` и перечисляются в `enabled.txt`; устанавливайте только доверенные модули. См. [docs/ENGINE-MODULES.md](docs/ENGINE-MODULES.md).

Где брать и как делать моды: [MHGURecomp-Mods](https://github.com/Oddity-git/MHGURecomp-mods), [MHGU GameBanana](https://gamebanana.com/mods/games/17088), [MHGU-Modding Wiki](https://github.com/RTHKKona/MHGU-Modding/wiki), [Forge](https://github.com/Fexty12573/forge).

## Сборка из исходников

Нужны Python 3.10+, Rust (`rustup target add armv7a-none-eabi`) и инструментарий C/C++; в Windows — MSYS2 UCRT64 (clang/lld/cmake и т. д.), в Linux — заголовки/загрузчик Vulkan, X11/Wayland и пакеты разработки для звука. При первой сборке скачиваются и проверяются по SHA-256 зафиксированные версии SDL3, shaderc и FFmpeg.

```bash
make gen GAME=/path/to/game    # рекомпиляция кода игры в C (generated/)
make -j4 GAME=/path/to/game    # сборка в build/
```

`build/` — готовый к запуску каталог (`mhguxx-relink`, `mhgugame.dll`/`.so`, `data/` в виде жёстких ссылок). Тесты рекомпилятора: `make test-lift`. Полные зависимости и сборка/релизы для Linux/Android/HarmonyOS: [docs/WINDOWS-CI.md](docs/WINDOWS-CI.md), [docs/PORT-OHOS-MIGRATION.md](docs/PORT-OHOS-MIGRATION.md) и скрипты платформ.

## Структура репозитория

| Путь | Содержимое |
| --- | --- |
| `tools/` | рекомпилятор (`lifter.py`, `neon.py`, `gen.py`, `nso.py`) и исследовательские/тестовые инструменты |
| `runtime/` | хост: CPU, ядро/потоки, сервисы Switch/HLE, сеть, NVN на Vulkan, настройки, ввод, сенсор, моды и панель облака |
| `mhxx/` | среда MHXX в общем лаунчере (из MHXXRecomp) |
| `android/`, `ohos/` | приложение Android и порт HarmonyOS (OHOS), лаунчеры и скрипты упаковки |
| `server/`, `cloud/` | серверы онлайн-хабов (оригинал и федерация v3) и MHGU CLOUD |
| `sdk/runtime-mod/`, `docs/` | SDK/примеры Runtime Mods и полная документация ([индекс](docs/README.md)) |
| `tests/`, `third_party/`, `extras/` | хостовые тесты, зафиксированные сторонние исходники, читы и значки сенсора |

## Участие

Приветствуются issue и pull request: мобильные платформы, сетевая игра, Runtime Mods, локализация и проверка на реальных устройствах. См. [CONTRIBUTING.md](CONTRIBUTING.md) и открытые задачи API V18 в [docs/RUNTIME-MODS-ABI-V18-HELP-WANTED.md](docs/RUNTIME-MODS-ABI-V18-HELP-WANTED.md).

## Лицензия

MHGUXX-Relink (включая MHGU CLOUD в `cloud/` и федеративные серверы в `server/federated/`) распространяется под **Mulan Permissive Software License v2 (MulanPSL-2.0)**, см. [LICENSE](LICENSE). Это форк [morerokk/MHGURecomp](https://github.com/morerokk/MHGURecomp); исходные уведомления MIT, сторонние лицензии и атрибуции (XTH, MHXXRecomp, mhgu-mods и др.) сохранены в [THIRD_PARTY_NOTICES](THIRD_PARTY_NOTICES). Значки сенсора и часть дополнительных ресурсов являются отдельными произведениями под лицензиями своих папок.

## Правовая информация

Проект не связан с Capcom или Nintendo и не одобрен ими. Monster Hunter — товарный знак Capcom. Репозиторий не содержит кода, данных или ключей игры; пожалуйста, покупайте игру, чтобы поддерживать разработчиков.
