<p align="center">
  <img src="docs/images/app-icon.svg" alt="MHGUXX-Relink 앱 아이콘" width="128">
  &nbsp;
  <img src="docs/images/logo.webp" alt="MHGUXX-Relink" width="560">
</p>

<p align="center"><a href="README.md">简体中文</a> · <a href="README.en.md">English</a> · <a href="README.ja.md">日本語</a> · <b>한국어</b> · <a href="README.es.md">Español</a> · <a href="README.fr.md">Français</a> · <a href="README.de.md">Deutsch</a> · <a href="README.ru.md">Русский</a></p>

<p align="center">
  <img src="https://img.shields.io/badge/builds-netdisk%20only-c58a2e?style=flat-square&labelColor=1d1e22" alt="컴파일된 빌드는 netdisk로 배포">
  <a href="LICENSE"><img src="https://img.shields.io/github/license/MHRelink/MHGUXX-Relink?style=flat-square&labelColor=1d1e22&color=c58a2e" alt="라이선스: MulanPSL-2.0"></a>
  <a href="https://github.com/MHRelink/MHGUXX-Relink/stargazers"><img src="https://img.shields.io/github/stars/MHRelink/MHGUXX-Relink?style=flat-square&label=stars&labelColor=1d1e22&color=c58a2e" alt="GitHub 스타"></a>
</p>

# MHGUXX-Relink

Nintendo Switch용 **Monster Hunter** 네이티브 재컴파일 런타임입니다.

같은 **MHGUXX-Relink** 실행 파일로 **Monster Hunter Generations Ultimate**(Switch 1.4.0)와 **Monster Hunter XX**(Switch 1.5.1)를 실행할 수 있습니다. 데스크톱 프로그램과 Android 앱은 시작할 때 게임을 선택한 뒤 해당 런타임으로 들어갑니다. 게임의 32비트 ARM 코드를 정적으로 C로 재컴파일하고, Switch 시스템 서비스와 NVN 그래픽 API를 호스트에서 재구현하며 Vulkan으로 렌더링합니다.

**Windows, Linux, Android, HarmonyOS(鸿蒙)** 를 지원합니다. HarmonyOS는 현재 MHGU만 지원하며 HarmonyOS PC(2in1 / x86_64)도 지원합니다.

> **이 프로젝트에는 게임 파일이 포함되어 있지 않습니다.** 정품 게임 사본에서 파일을 직접 추출해야 하며, 게임 파일·키·획득 방법이나 링크를 제공하지 않습니다.

문제가 있으면 `log.txt`를 첨부해 [이슈](https://github.com/MHRelink/MHGUXX-Relink/issues/new/choose)를 등록해 주세요. MHGU/MHXX 공유 런처 설명은 [docs/SHARED-LAUNCHER.md](docs/SHARED-LAUNCHER.md)에 있습니다.

## 주요 기능

<a id="에뮬레이터와-크로스플레이-실험적"></a>

- **그래픽**: 해상도·슈퍼샘플링, MSAA, FXAA, FSR 3.1 업스케일링, HDR, VSync, 시야 거리 증가, 원하는 와이드 화면 비율과 울트라와이드 HUD 옵션.
- **프레임 레이트**: 30–240 fps, 고프레임에서 에뮬레이터에서 흔히 생기는 게임 버그 수정.
- **조작**: 대부분의 SDL 컨트롤러, 키보드·마우스, 자이로 모션 센서, 키/액션 리바인딩, Xbox / PlayStation / Switch / 키보드 마우스 버튼 표시.
- **터치 조작(Android / HarmonyOS 휴대폰)**: 가상 스틱, 직접 각도 카메라 드래그, 버튼별 토글/홀드, 조합 버튼, 수렵기술·아이템 바 제스처, 몬스터 락온, 32종 아이콘 세트, 현지화된 레이아웃 편집기. 자세한 내용: [docs/TOUCH-CONTROLS.md](docs/TOUCH-CONTROLS.md).
- **멀티플레이**: 로컬 통신 온라인 허브, Mod 방/일반 방, 실험적 크로스플레이, 중도 참가(Mid-join), 실험적 늦은 참가(Late join), 음성 채팅, 지연 보정, MHGF v3 연합 서버. [docs/MIDJOIN.md](docs/MIDJOIN.md), [docs/FEDERATION.md](docs/FEDERATION.md).
- **클라우드 세이브(MHGU CLOUD)**: JianguoYun(Nutstore) WebDAV 백업/복원, 로컬 ZIP 보관, MHGU ↔ 3DS MHXX 세이브 양방향 변환. [cloud/README.md](cloud/README.md).
- **Mod**: romfs/exefs 데이터 Mod, Forge 플러그인, **Runtime Mods**(Lua / WASM / 네이티브, 무기·스타일·수렵기술·몬스터·퀘스트·맵 등록 내장)가 공존할 수 있습니다. 아래 [Mod](#mod) 참고.
- **편의 기능**: F1 설정 메뉴(스트리머 모드, 고해상도 텍스처 팩, Android 사용자 드라이버, 클라우드 세이브), 컷신 빨리 감기, Discord Rich Presence, 백그라운드 FPS 제한, 업데이트 알림, Pause/Suspend.

포함된 MHXX 런타임과의 기능 비교: [docs/XX-PORT-PARITY.md](docs/XX-PORT-PARITY.md).

## 요구 사항

- **Windows**: 64비트 Windows 7 이상.
- **Linux**: 64비트, glibc 2.39 이상(Ubuntu 24.04, Linux Mint 22, Debian 13, SteamOS 3.7, Arch, Fedora 40 확인).
- **CPU**: SSE4.2 지원(2009년 이후 Intel Core i3/i5/i7, AMD FX/Ryzen 이상).
- **GPU**: Vulkan 1.2, VRAM 1GB 이상(2016년 이후).
- **RAM**: 4GB.
- **Android / HarmonyOS 휴대폰**: 64비트 ARM, Vulkan 1.1, Android 10+ 또는 HarmonyOS NEXT; 컨트롤러 또는 터치 조작.
- **게임 파일**: 본인의 Monster Hunter Generations Ultimate 1.4.0(Title ID `0100770008DD8000`, `main` 빌드 ID `FB08F1D20FD1204F`로 시작) 또는 Monster Hunter XX 1.5.1 사본.

macOS는 커뮤니티 포크 [mhvuze/MHGURecomp](https://github.com/mhvuze/MHGURecomp/releases)를 참고하세요.

## 설치

이 저장소는 **소스만** 제공합니다. 공식 빌드(Windows, Linux, Android, HarmonyOS 휴대폰)는 커뮤니티 netdisk로 배포하며, 프리뷰 빌드는 GitHub Releases에 소스와 빌드 산출물이 올라갈 수 있습니다.

1. 빌드를 내려받아 압축을 풉니다(또는 소스에서 직접 빌드).
2. 본인 게임에서 추출한 `exefs`와 `romfs`를 `data/`에 둡니다(`exefs`는 업데이트, `romfs`는 본체에 업데이트를 덮어쓴 것):

   ```
   MHGUXX-Relink/
     mhguxx-relink.exe
     mhgugame.dll
     data/
       exefs/
       romfs/
   ```

   같은 실행 파일로 게임 파일을 직접 설치할 수도 있습니다: `--install-game ...` / `--install-update ...` / `--install-keys ...`([docs/GAME-INSTALL.md](docs/GAME-INSTALL.md)).
3. `mhguxx-relink.exe`(Linux는 `./mhguxx-relink`)를 실행합니다. Android는 APK, HarmonyOS는 HAP를 설치합니다.

주요 파일 위치:

| 항목 | 위치 |
| --- | --- |
| 설정 | `mhguxx-relink.ini`(삭제하면 초기화) |
| 세이브 | `%APPDATA%\MHGUXX-Relink\save\`(Linux: `~/.local/share/MHGUXX-Relink/save/`) 또는 설정의 Save folder |
| 로그 | `log.txt`(이슈에 첨부) |
| 스크린샷 | `shots\`(F12) |
| Mod / 엔진 모듈 / 치트 | `mods\` / `engine_modules\` / `cheats\` |

Android·HarmonyOS 휴대폰·HarmonyOS PC 빌드/서명 방법: [docs/PORT-OHOS-MIGRATION.md](docs/PORT-OHOS-MIGRATION.md), [docs/PARITY-ANDROID-OHOS.md](docs/PARITY-ANDROID-OHOS.md).

## 조작과 설정

- 컨트롤러는 연결만 하면 됩니다(SDL). 여러 개가 연결돼 있으면 사용할 컨트롤러의 버튼을 한 번 누릅니다.
- 키보드·마우스 기본값: `WASD` 이동, 마우스 시점, 좌/우 클릭 X/A, Space 또는 `R`/휠 클릭 B/Y, 휠로 아이템 전환, `Q/E`와 `Tab/T`는 L/R·ZL/ZR, 방향키는 십자키.
- 주요 키: `F1` 설정 메뉴(`Plus`+`Minus`도 가능), `F11`/`Alt+Enter` 창/전체 화면 전환, `F12` 스크린샷, `Pause` 오프라인 일시정지.
- 모든 설정은 설명과 함께 `mhguxx-relink.ini`에도 저장됩니다. [docs/SETTINGS_UI.md](docs/SETTINGS_UI.md), [docs/GAME-ACTIONS.md](docs/GAME-ACTIONS.md).

## Mod

`mods/`(romfs 데이터 Mod, `.pchtxt`/`.ips` 패치, 구형 `subsdk` 모듈, Forge `.nro` 플러그인)와 `runtime_mods/`(Runtime Mods, 모든 플랫폼에서 `enabled.txt` 없이 자동 로드)에 넣을 수 있습니다.

- **Forge 플러그인**: 내장 로더가 `romfs/nativeNX/plugins/`의 `.nro`를 실행합니다. `Insert`로 Forge 메뉴를 엽니다(F1에서 변경 가능).
- **Runtime Mods(RM API)**: LuaJIT / Lua 5.4, WASM(WAMR), 네이티브 모드로 훅, 이벤트, UI/HUD, 입력, 세이브, 네트워크, 콘텐츠 등록, 컨트롤러, 몬스터, 퀘스트, 커스텀 무기/스타일/수렵기술을 추가할 수 있습니다. 세 백엔드는 같은 내장 등록 백엔드를 쓰며 구형 Forge/SDK 콘텐츠와 공존합니다.
  - 문서: [RM API 참고](docs/RUNTIME-MODS-API.md) · [제작 가이드](docs/RUNTIME-MODS-GUIDE.md) · [SDK와 예제](sdk/runtime-mod/README.md) · [몬스터 컨트롤러](docs/RUNTIME-MODS-MONSTERS.md)
  - 도구: [MHGUXX-RM-Tools](https://github.com/MHRelink/MHGUXX-RM-Tools)(스캐폴딩, 검사, 패키징, 릴리스/서명, RM Workbench 데스크톱 앱)
- **엔진 모듈**: 포트 자체를 확장하는 네이티브 프로그램(업스케일러 등). `engine_modules/`에 넣고 `enabled.txt`에 등록합니다. 신뢰하는 모듈만 설치하세요. [docs/ENGINE-MODULES.md](docs/ENGINE-MODULES.md).

Mod 배포 및 제작 리소스: [MHGURecomp-Mods](https://github.com/Oddity-git/MHGURecomp-mods), [MHGU GameBanana](https://gamebanana.com/mods/games/17088), [MHGU-Modding Wiki](https://github.com/RTHKKona/MHGU-Modding/wiki), [Forge](https://github.com/Fexty12573/forge).

## 소스에서 빌드

Python 3.10+, Rust(`rustup target add armv7a-none-eabi`), C/C++ 툴체인이 필요합니다. Windows는 MSYS2 UCRT64(clang/lld/cmake 등), Linux는 Vulkan 헤더/로더, X11/Wayland, 오디오 개발 패키지가 필요합니다. 첫 빌드에서 고정 버전의 SDL3, shaderc, FFmpeg 소스를 내려받아 SHA-256을 검증합니다.

```bash
make gen GAME=/path/to/game    # 게임 코드를 C로 재컴파일(generated/)
make -j4 GAME=/path/to/game    # build/로 빌드
```

`build/`는 바로 실행 가능한 폴더입니다(`mhguxx-relink`, `mhgugame.dll`/`.so`, 하드 링크 `data/`). 재컴파일러 테스트는 `make test-lift`. 자세한 의존성과 Linux/Android/HarmonyOS 빌드·릴리스는 [docs/WINDOWS-CI.md](docs/WINDOWS-CI.md), [docs/PORT-OHOS-MIGRATION.md](docs/PORT-OHOS-MIGRATION.md)와 플랫폼 스크립트를 참고하세요.

## 저장소 구조

| 경로 | 내용 |
| --- | --- |
| `tools/` | 재컴파일러(`lifter.py`, `neon.py`, `gen.py`, `nso.py`)와 연구/테스트 도구 |
| `runtime/` | 호스트: CPU, 커널/스레드, Switch 서비스/HLE, 네트워크, Vulkan NVN, 설정, 입력, 터치, Mod, 클라우드 패널 |
| `mhxx/` | 공유 런처의 MHXX 런타임(MHXXRecomp 기반) |
| `android/`, `ohos/` | Android 앱과 HarmonyOS(OHOS) 포트, 런처, 패키징 스크립트 |
| `server/`, `cloud/` | 온라인 허브 서버(원본과 연합 v3)와 MHGU CLOUD |
| `sdk/runtime-mod/`, `docs/` | Runtime Mods SDK/예제와 전체 문서([문서 색인](docs/README.md)) |
| `tests/`, `third_party/`, `extras/` | 호스트 테스트, 고정 서드파티 소스, 치트·터치 아이콘 등 |

## 기여

이슈와 PR을 환영합니다. 모바일, 멀티플레이, Runtime Mods, 현지화, 실기 검증 모두 환영합니다. 개발·검증 규칙은 [CONTRIBUTING.md](CONTRIBUTING.md), V18 API 미할당 항목은 [docs/RUNTIME-MODS-ABI-V18-HELP-WANTED.md](docs/RUNTIME-MODS-ABI-V18-HELP-WANTED.md)를 보세요.

## 라이선스

MHGUXX-Relink(`cloud/`의 MHGU CLOUD와 `server/federated/` 연합 서버 포함)는 **Mulan Permissive Software License v2(MulanPSL-2.0)** 로 배포됩니다([LICENSE](LICENSE)). [morerokk/MHGURecomp](https://github.com/morerokk/MHGURecomp)의 포크이며, 업스트림 MIT 고지, 서드파티 라이선스, XTH·MHXXRecomp·mhgu-mods 등 크레딧은 [THIRD_PARTY_NOTICES](THIRD_PARTY_NOTICES)에 보존되어 있습니다. 터치 아이콘 등 일부 추가 에셋은 각 폴더의 라이선스를 따르는 별도 저작물입니다.

## 법적 고지

이 프로젝트는 Capcom 또는 Nintendo와 무관하며 승인받지 않았습니다. Monster Hunter는 Capcom의 상표입니다. 저장소에는 게임 코드·데이터·키가 포함되어 있지 않습니다. 정품을 구매해 개발자를 지원해 주세요.
