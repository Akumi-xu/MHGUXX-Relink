<p align="center">
  <img src="docs/images/app-icon.svg" alt="MHGUXX-Relink app icon" width="128">
  &nbsp;
  <img src="docs/images/logo.webp" alt="MHGUXX-Relink" width="560">
</p>

<p align="center"><a href="README.md">简体中文</a> · <a href="README.en.md">English</a> · <a href="README.ja.md">日本語</a> · <b>한국어</b> · <a href="README.es.md">Español</a> · <a href="README.fr.md">Français</a> · <a href="README.de.md">Deutsch</a> · <a href="README.ru.md">Русский</a></p>

<p align="center">
  <a href="#설치"><img src="https://img.shields.io/badge/builds-netdisk%20only-c58a2e?style=flat-square&labelColor=1d1e22" alt="컴파일된 빌드는 저장소가 아닌 netdisk로 배포됩니다"></a>
  <a href="#요구-사항"><img src="https://img.shields.io/badge/%ED%94%8C%EB%9E%AB%ED%8F%BC-Windows%20%C2%B7%20Linux%20%C2%B7%20Android%20%C2%B7%20HarmonyOS-c58a2e?style=flat-square&labelColor=1d1e22" alt="플랫폼: Windows, Linux, Android, HarmonyOS"></a>
  <a href="LICENSE"><img src="https://img.shields.io/github/license/MHRelink/MHGUXX-Relink?style=flat-square&label=%EB%9D%BC%EC%9D%B4%EC%84%A0%EC%8A%A4&labelColor=1d1e22&color=c58a2e" alt="라이선스: MulanPSL-2.0"></a>
  <a href="https://github.com/MHRelink/MHGUXX-Relink/stargazers"><img src="https://img.shields.io/github/stars/MHRelink/MHGUXX-Relink?style=flat-square&label=%EC%8A%A4%ED%83%80&labelColor=1d1e22&color=c58a2e" alt="GitHub 스타"></a>
</p>

<p align="center">
  <a href="https://discord.gg/mdNPWfKBXf"><img src="https://img.shields.io/badge/Discord-MHGU%20Mod%20Community-5865f2?style=flat-square&logo=discord&logoColor=white&labelColor=1d1e22" alt="MHGU Mod Community Discord 참가하기"></a>
  <a href="https://github.com/Oddity-git/MHGURecomp-mods"><img src="https://img.shields.io/badge/%EB%AA%A8%EB%93%9C-%ED%85%8C%EC%8A%A4%ED%8A%B8%EB%90%9C%20%EB%AA%A8%EB%93%9C%20%EB%AA%A9%EB%A1%9D-2ea44f?style=flat-square&logo=github&labelColor=1d1e22" alt="MHGUXX-Relink에서 테스트된 모드"></a>
</p>

<p align="center">
  <a href="#설치"><b>다운로드</b></a> ·
  <a href="#설치">설치</a> ·
  <a href="#android">Android</a> ·
  <a href="#harmonyos">HarmonyOS</a> ·
  <a href="#조작">조작</a> ·
  <a href="#설정">설정</a> ·
  <a href="#모드">모드</a> ·
  <a href="#소스에서-빌드하기">소스에서 빌드</a> ·
  <a href="FAQ.ko.md">자주 묻는 질문</a>
</p>

# MHGUXX-Relink

Nintendo Switch용 **Monster Hunter** 게임을 위한 네이티브 리컴파일 런타임입니다. 현재는 **Monster Hunter Generations
Ultimate**(Switch, 버전 1.4.0)를 실행하며, 이름에 **XX**가 들어간 것은 앞으로 런타임을 확장해 Switch용 **Monster
Hunter XX**도 실행할 수 있게 하려는 계획 때문입니다. MHXX 지원은 아직 제공되지 않으며 추후 계획입니다.

게임의 32비트 ARM 코드를 C로 정적 리컴파일해 호스트 런타임에서 실행합니다. Switch 시스템 서비스와 NVN 그래픽 API는
Windows, Linux, Android, HarmonyOS 휴대폰에서 다시 구현했으며 렌더링에는 Vulkan을 사용합니다. 현재 Windows, Linux, Android, HarmonyOS 휴대폰을 지원하며, **HarmonyOS PC(2in1 / x86_64) 지원**: `PLATFORM=ohos-x86_64`(`ohos/ohos-x86_64.mk`)로 빌드하며 키보드/마우스와 창 모드 2in1을 지원합니다. [HarmonyOS](#harmonyos) 참고.

> **게임 파일은 포함되어 있지 않습니다.** 본인의 Switch에서 직접 덤프한 게임 사본이 필요합니다. 이 프로젝트는 덤프
> 방법을 설명하지 않으며, 게임 파일이나 키, 또는 그 링크를 제공하지 않습니다.

**상태: 완전히 플레이 가능**하며, 싱글플레이와 멀티플레이 모두 됩니다. 여기저기 버그가 있을 수 있으니, 버그를 발견하면 `log.txt`를 첨부해 [이슈를 등록](https://github.com/MHRelink/MHGUXX-Relink/issues/new/choose)해 주세요.

> 이 문서는 [영어 README](README.en.md)의 번역본입니다. 내용이 서로 다르면 영어 원문이 우선합니다.

## Switch 버전 대비 추가된 기능

| 분야 | 추가된 내용 |
| --- | --- |
| **그래픽** | 해상도, 렌더 해상도(슈퍼샘플링), MSAA, FXAA, FSR 3.1 업스케일링, HDR 출력, VSync, 더 먼 렌더 거리 |
| **화면** | 모든 와이드스크린 화면 비율(16:10, 16:9 또는 그보다 넓은 비율) 지원, 울트라와이드용 HUD 조정 옵션 |
| **프레임 레이트** | 30~240fps 사이의 원하는 프레임 레이트. 에뮬레이터에서 높은 프레임 레이트로 GU를 실행할 때 흔히 생기는 버그도 수정했습니다 |
| **조작** | 거의 모든 컨트롤러 지원(SDL), 네이티브 키보드+마우스 지원. |
| **터치 조작(Android / HarmonyOS 휴대폰)** | 화면 스틱(오른쪽 스틱과 방향 버튼은 토글 버튼 뒤에 숨겨진 상태로 시작), 카메라 드래그, 페이스·숄더 버튼, 6개의 선택 조합 버튼과 단축 버튼, 32세트 아이콘(세트당 113개), 무기에 따라 바뀌는 아이콘, 납도/발도 상태·스타일·오토모 아이루(Prowler)까지 완전 반영, 헌터 아트(수기) 탭, 아이템 바 스와이프/탭, 몬스터 록온(대상 아이콘 탭/길게 누르기, R3, 자물쇠 버튼), 현지화된 레이아웃 편집기. 자세한 내용: [docs/TOUCH-CONTROLS.md](docs/TOUCH-CONTROLS.md) |
| **클라우드 저장(Windows / Linux / Android / HarmonyOS 휴대폰)** | **MHGU CLOUD**: JianguoYun(Nutstore) WebDAV로 세이브 백업·업로드·다운로드·복원, 로컬 ZIP 보관, MHGU와 3DS MHXX 세이브 양방향 변환을 지원합니다. Windows와 Linux에서는 설정 메뉴 안에서 패널을 열고, Android와 HarmonyOS 휴대폰에서는 전체 화면 페이지를 사용합니다. Android와 HarmonyOS 휴대폰에서는 게임 세이브가 끝나면 새 클라우드 사본을 바로 업로드하도록 제안하며, 내려받은 세이브는 다음 시작 때 안전하게 적용되도록 대기시킵니다(클라우드 저장 개선과 자동 클라우드 저장 제안은 XTH에서 가져옴). 자세한 내용: [cloud/README.md](cloud/README.md) |
| **멀티플레이** | "Local Wireless"(로컬 통신) 기능을 통한 온라인 플레이. 온라인 서버가 미리 설정되어 있지만, 직접 서버를 호스팅하거나 39500 포트를 포워딩해 친구와 직접 연결할 수도 있습니다. |
| **연합 허브 서버** | 집회소 서버에는 원본 Go 구현과 Go·Python·Rust **MHGF v3** 연합 구현이 함께 있습니다. TLS 제어 평면, 서명된 서버 광고, 직접/릴레이 피어 연결로 서로 다른 서버의 집회소를 연결합니다: [server/README.md](server/README.md), [docs/FEDERATION.md](docs/FEDERATION.md) |
| **멀티플레이 옵션** | 플레이어 간 소형 몬스터 동기화, 플레이어 수에 따른 몬스터 체력 배율(선택), 멀티플레이 집회소에서 마을 퀘스트 플레이, 긴급 및 이명 퀘스트 클리어를 모두에게 인정. **중간 합류**(Mid-join, XTH에서 가져옴): 이미 같은 방에 있는 플레이어가 진행 중인 퀘스트에 네트워크 설정 페이지에서 합류할 수 있습니다([docs/MIDJOIN.md](docs/MIDJOIN.md) 참고) |
| **편의 기능** | 건너뛸 수 없는 컷신을 A로 빨리 감기, 게임 내 PC 설정 메뉴(F1 또는 `Plus`+`Minus`), Discord Rich Presence |
| **늦은 합류(Late join)** | 실험적: 집회소의 퀘스트는 그 퀘스트에 있는 모든 헌터가 이 옵션을 켜 두면 호스트가 출발한 뒤에도 합류할 수 있습니다(크로스플레이 집회소의 에뮬레이터 플레이어는 [Late Join 플러그인](https://github.com/Huss3A/MHGU-LateJoin) 필요). 퀘스트 보드에 합류 가능 여부가 표시됩니다. |
| **랙 보정** | 최신 세대 몬스터 헌터 게임과 비슷한 네트워크 수정 및 개선된 넷코드 |
| **커스텀 드라이버(Android)** | 설정의 Android 탭에서 직접 준비한 Vulkan 드라이버(예: Mesa Turnip 빌드)로 게임을 실행합니다: `drivers/` 폴더, `.zip` 가져오기, 선택하지 않으면 시스템 드라이버. 자세한 내용: [docs/CUSTOM-DRIVERS.md](docs/CUSTOM-DRIVERS.md) |
| **모드** | 에뮬레이터에서 작동하는 거의 모든 모드가 여기서도 작동합니다. Forge 플러그인도 네이티브로 지원합니다([모드](#모드))! |
| **치트 코드** | 에뮬레이터용 치트 코드도 거의 모두 작동합니다. ([치트](#치트)) 참고. |

**AMD FSR 4를 지원하려면 이 모듈을 사용하세요: https://github.com/Huss3A/mhguxx-relink-fsr4-module**

## 요구 사항

- OS: Windows 7 이상 64비트, 또는 glibc 2.39 이상의 64비트 Linux. 다음 Linux 배포판에서 작동이 확인되었습니다(Vulkan 지원 필요):
    - Ubuntu 24.04
    - Linux Mint 22
    - Debian 13
    - SteamOS 3.7
    - Arch
    - Fedora 40
- CPU: 2009년 이후 출시된 CPU(SSE4.2 지원 필요: Intel Core i3/i5/i7 1세대 이상, AMD FX 또는 Ryzen 이상)
- GPU: 2016년 이후 출시된 GPU(Vulkan 1.2 지원 필요), VRAM 1GB 이상
- RAM: 4GB
- Android(실험적): Android 10 이상, Vulkan 1.1을 지원하는 64비트 ARM 기기. 컨트롤러 또는 화면 터치 조작과 함께 사용합니다. [Android](#android), [docs/TOUCH-CONTROLS.md](docs/TOUCH-CONTROLS.md) 참고.
- HarmonyOS 휴대폰: Vulkan 1.1을 지원하는 64비트 ARM HarmonyOS NEXT 휴대폰. 컨트롤러 또는 화면 터치 조작을 사용합니다. OHOS 포트는 `ohos/`에 있으며 [HarmonyOS](#harmonyos)를 참고하세요. **HarmonyOS PC(2in1 / x86_64) 지원**: `PLATFORM=ohos-x86_64`(`ohos/ohos-x86_64.mk`)로 빌드하며 키보드/마우스와 창 모드 2in1을 지원합니다. [HarmonyOS](#harmonyos) 참고.
- Monster Hunter Generations Ultimate 버전 1.4.0의 게임 파일. Switch나 Ryujinx에서 패치가 적용된 상태로 추출할 수 있습니다.
    - (타이틀 ID `0100770008DD8000`, `main` 실행 파일의 빌드 ID가 `FB08F1D20FD1204F`로 시작)
 
**Mac OSX 지원은 mhvuze의 포크를 확인하세요! https://github.com/mhvuze/MHGURecomp/releases**

## 설치

**이 저장소는 소스 코드만 제공합니다.** 이 저장소와 GitHub Releases에는 컴파일된 프로그램, 설치 파일, APK, HAP 또는 기타 빌드 산출물을 게시하지 않습니다. 컴파일된 빌드(Windows, Linux, Android, HarmonyOS 휴대폰)는 우리 **netdisk**를 통해 배포하며, netdisk 재전송이 개발 비용 유지에 쓰입니다. 다운로드 주소는 커뮤니티 공지에서 확인하거나 관리자에게 문의하세요. [소스에서 빌드](#소스에서-빌드하기)도 가능합니다.

Monster Hunter Generations Ultimate 1.4.0의 `exefs`와 `romfs` 폴더가 필요합니다. Ryujinx를 쓰고 있었다면 게임을 우클릭해(1.4.0 타이틀 업데이트가 적용되어 있는지 확인하세요) 패치가 적용된 상태로 게임 파일을 추출(Extract)할 수 있습니다. Yuzu에도 비슷한 기능이 있으며, 다른 도구로 게임 파일을 추출해도 됩니다.

다른 도구로 파일을 추출할 수도 있지만, 기본 게임 파일과 1.4.0 타이틀 업데이트를 모두 추출해야 합니다. 타이틀 업데이트의 `exefs`와 `romfs` 파일은 기본 게임 파일 위에 덮어써야 합니다.

1. 릴리스 zip을 원하는 곳에 압축 해제하세요. 예: `C:\Games\MHGUXX-Relink\`.
2. 게임의 `exefs`와 `romfs` 폴더를 `data` 하위 폴더에 넣으세요. 다음과 같은 구조가 되어야 합니다:

   ```
   MHGUXX-Relink\
     mhguxx-relink.exe
     mhgugame.dll
     (기타 .dll 파일)
     data\
       exefs\
         main
         main.npdm
         rtld
         sdk
         subsdk0
       romfs\
         nativeNX\
         (나머지 게임 romfs)
   ```

   `exefs`는 1.4.0 업데이트의 것이어야 하고, `romfs`는 기본 게임의 romfs 위에 업데이트 파일을 합친 것이어야
   합니다. 파일은 약 35,500개, 12.3GB 정도입니다.
3. `mhguxx-relink.exe`를 실행하세요.

### 최신 버전 유지

새 빌드는 우리 netdisk에 게시됩니다. 업데이트하려면 새 패키지를 내려받아 기존 파일 위에 압축을 풀거나(Windows/Linux), 새 APK를 기존 앱 위에 설치하세요(Android/HarmonyOS 휴대폰). 세이브, 모드, 게임 파일, 설정은 그대로 유지됩니다. GitHub 릴리스 자동 업데이터(`mhguxx-relink-updater`)는 이 배포에 사용하지 않습니다. 저장소와 GitHub Releases에 컴파일된 산출물을 게시하지 않기 때문입니다.

### 파일 위치

| 항목 | 위치 |
| --- | --- |
| 설정 | `mhguxx-relink.ini` (설정을 초기화해야 할 때는 삭제해도 됩니다) |
| 세이브 데이터 | `%APPDATA%\MHGUXX-Relink\save\` (Linux: `~/.local/share/MHGUXX-Relink/save/`), 또는 설정 메뉴에서 세이브 폴더(Save folder)로 지정한 폴더(메뉴 옵션 탭, `mhguxx-relink.ini`의 `SaveLocation`) |
| 로그 | `log.txt`. 이슈를 등록할 때 이 파일을 첨부해 주세요 |
| 스크린샷 | `shots\` (F12 키) |
| 모드 | `mods\` 모드마다 폴더 하나(아래 참고) |
| 엔진 모듈 | `engine_modules\` (아래 참고) |
| 치트 | `cheats\` 치트 코드가 담긴 `.txt` 파일(아래 참고) |
| 셰이더 캐시 | `cache\` |

Switch의 기존 세이브를 가져오려면 `system`과 `system_backup` 파일을 `%APPDATA%\MHGUXX-Relink\save\save_0\`(Linux: `~/.local/share/MHGUXX-Relink/save/save_0/`)에 넣으세요.

### Android

**Android 버전은 실험적입니다!** 다음이 필요합니다:

- 64비트 ARM 프로세서, Android 10 이상, Vulkan 1.1을 지원하는 GPU 드라이버(FSR은 Vulkan 1.2 필요)를 갖춘 휴대폰,
  태블릿 또는 Android TV 기기. 최근 출시된 중급 이상 기기(Snapdragon 865 이상)와 6GB 이상의 RAM을 기준으로 생각하세요.
  NVIDIA Shield TV Pro 2019(3GB)에서도 실행되며, 수렵 중 41~45fps가 나옵니다.
- 컨트롤러(블루투스 또는 USB) 또는 화면 터치 조작(Android에서 기본 켜짐; 32세트 아이콘, 레이아웃 편집기, 터치에 맞춘 설정 메뉴는 [docs/TOUCH-CONTROLS.md](docs/TOUCH-CONTROLS.md) 참고).
- 게임 파일을 위한 약 13GB의 여유 공간(앱이 다른 폴더에서 파일을 복사해 오는 동안에는 26GB).

1. 우리 netdisk에서 `Android-MHGUXX-Relink.<버전>.apk`를 내려받아 기기에서 여세요. 처음에는 Android가 브라우저나
   파일 관리자에서 앱을 설치하도록 허용할지 묻습니다.
2. 게임의 `exefs`와 `romfs` 폴더를 기기의 아무 곳(예: `Download` 폴더나 SD 카드)에 한 폴더 안에 함께 넣으세요.
   **MHGUXX-Relink**를 실행하면 게임 파일을 찾을 수 없다는 메시지와 함께 **Import game files**(게임 파일 가져오기)를 제안합니다.
   `exefs`와 `romfs`가 들어 있는 폴더를 선택하면 앱이 자체 폴더로 복사합니다(몇 분 걸립니다). 복사가 끝나면
   원본은 삭제해도 됩니다.

   공간이 부족하거나 파일이 USB 드라이브나 SD 카드에 있나요? 그럴 때는 대신 **Use where they are**(있는 위치에서 사용)를
   선택하세요. 아무것도 복사하지 않고 게임이 그 폴더에서 파일을 읽으므로, 플레이하는 동안 드라이브가 연결되어 있어야
   합니다. Android가 앱에 "모든 파일 액세스"를 허용할지 묻습니다. 용량이 큰 USB 드라이브라면 첫 실행에 몇 분 걸릴 수 있습니다.
3. 또는 PC에서 복사할 수도 있습니다. 앱을 한 번 실행하고(앱 폴더가 만들어집니다), 기기를 USB로 PC에 연결한 뒤
   기기에서 **파일 전송**을 선택하세요. PC에서 기기 저장소를 열고 `Android\data\io.github.morerokk.mhguxxrelink\files\`로 이동해 게임의 `exefs`와 `romfs` 폴더를
   그 안의 `data` 폴더에 복사하세요:

   ```
   Android/data/io.github.morerokk.mhguxxrelink/files/
     data/
       exefs/
         main
         (main.npdm, rtld, sdk, subsdk0)
       romfs/
         nativeNX/
         (나머지 게임 romfs)
   ```

   PC에 `files`나 `data` 폴더가 보이지 않으면 기기를 재시작한 뒤 다시 연결하세요(또는 `data` 폴더를 직접
   만드세요). Android 11 이상에서는 기기 자체 파일 관리자로 `Android/data`를 열 수 없으므로 PC를 사용하세요.
   [adb](https://developer.android.com/tools/adb)가 있다면 터미널에서 푸시할 수도 있습니다:
   `adb push exefs romfs /sdcard/Android/data/io.github.morerokk.mhguxxrelink/files/data/`
4. 컨트롤러를 사용한다면 연결하고 게임을 시작하세요.

첫 실행 선택지, 폴더/권한 안내, 복사 진행률과 오류는 앱 자체의 어두운 청동/금색 대화상자(앱 아이콘·워드마크,
중국어 시스템 또는 메뉴 언어가 中文일 때 중국어)로 표시됩니다. Android 자체 폴더 선택기는 시스템 언어를 따릅니다.
다른 시스템 언어는 현재 이 대화상자들을 영어로 표시합니다.

### HarmonyOS

**HarmonyOS 휴대폰은 지원됩니다**: `ohos/`의 OHOS 포트를 통해 동일한 런타임을 `libmhgucore.so`로 빌드하고
(`make PLATFORM=ohos`) `ohos/mhgu-hap`의 네이티브 HAP 런처(패키지 `com.mhgu.relink.ohos`)로 실행합니다. 터치 조작,
설정 메뉴, 클라우드 저장, 모드와 Android 측 레이아웃/UI 작업은 Android 포트와 공유하거나 맞춰져 있습니다. 빌드·서명·설치 단계와
실기기 검증 기록은 [docs/PORT-OHOS-MIGRATION.md](docs/PORT-OHOS-MIGRATION.md),
[ohos/docs/PORT-VALIDATION.md](ohos/docs/PORT-VALIDATION.md), [docs/PARITY-ANDROID-OHOS.md](docs/PARITY-ANDROID-OHOS.md)를
참고하세요. 이 저장소와 GitHub Releases에는 컴파일된 빌드를 게시하지 않으며, Windows, Linux, Android, HarmonyOS 휴대폰
빌드는 우리 netdisk를 통해 배포합니다(HarmonyOS 휴대폰 빌드는 OHOS 툴체인으로 소스에서 빌드할 수도 있습니다).
게임 파일(`exefs`, `romfs`)은 여전히 직접 준비해야 합니다.

**HarmonyOS PC(2in1 / x86_64) 지원**: `make PLATFORM=ohos-x86_64`(`ohos/ohos-x86_64.mk`)로 x86_64 `libmhgucore.so`를 빌드하며 `ohos/mhgu-hap` NAPI 모듈이 로드합니다. HAP의 `deviceTypes`에 `2in1`이 포함되어 2in1 기기/PC 에뮬레이터에서 창 모드와 키보드/마우스로 동작합니다. 휴대폰은 기존대로 `PLATFORM=ohos`(arm64)입니다. 빌드/서명 절차는 [docs/PORT-OHOS-MIGRATION.md](docs/PORT-OHOS-MIGRATION.md)와 `ohos/ohos-x86_64.mk` 참고; 휴대폰과 마찬가지로 이 저장소/GitHub Releases에는 PC 빌드 산출물이 없으므로 소스에서 빌드해야 합니다.

## 조작

Android와 HarmonyOS 휴대폰에서는 화면 터치 조작이 컨트롤러와 함께(또는 단독으로) 작동합니다:
[docs/TOUCH-CONTROLS.md](docs/TOUCH-CONTROLS.md) 참고.

SDL을 지원하기만 하면 세상의 거의 모든 컨트롤러가 작동할 겁니다. 두 대 이상 연결되어 있다면(예: 컨트롤러를 꽂은 Steam Deck) 사용하려는 컨트롤러의 버튼을 누르세요. Nintendo가 아닌 컨트롤러에서 페이스 버튼을 꼭 바꾸고 싶다면 .ini 파일을 열어 `FaceButtons = Label`로 설정하세요. 다만 그보다는 버튼 안내를 컨트롤러에 맞춰 주는 모드를 설치하는 것을 추천합니다.

키보드와 마우스도 지원하며, 지금도 의외로 꽤 쓸 만합니다. 기본 키 설정:

| 키 | Switch 버튼 |
| --- | --- |
| W A S D | 왼쪽 스틱(왼쪽 Shift를 누르고 있으면 걷기) |
| 마우스 | 카메라 |
| 왼쪽 클릭 / 오른쪽 클릭 | X / A |
| Space / R 또는 가운데 클릭 | B / Y |
| 마우스 휠 | 아이템 바: 위 = 왼쪽 아이템, 아래 = 오른쪽 아이템(수렵 중에는 L을 누를 필요 없음) |
| Q / E | L / R |
| Tab / T | ZL / ZR |
| Enter / Backspace | Plus / Minus |
| 방향키 | 방향 버튼 |
| Ctrl / Alt | 왼쪽 / 오른쪽 스틱 누르기 |

설정 메뉴(F1)의 조작 > 키 설정에서 바꿀 수 있습니다. 한 동작에 키를 최대 2개까지 지정할 수 있습니다.

Escape, Insert, F1, F7~F12는 리컴프가 사용하므로 지정할 수 없습니다.

헌터 이름을 정하거나 아이템 세트 이름을 바꿀 때처럼 게임이 키보드 입력을 요구할 때가 있습니다. 키보드로 텍스트를 입력하고, `ENTER`로 확인하거나 `ESC`로 취소하세요. 멀티플레이 로비에서는 `/` 키로 자유 채팅을 할 수 있습니다. 온라인 집회소나 주점에서는 오른쪽 아래 버튼 안내에 이 키가 **채팅**으로 표시되며(컨트롤러로 플레이할 때도 키보드 키로 표시), 정형문과 채팅 기록을 여는 게임 자체의 ZR 안내는 **채팅 로그**라는 이름이 됩니다(게임 언어의 텍스트 그대로).

그 밖의 유용한 키:

- F1: 설정 메뉴
- Alt+Enter 또는 F11: 창 모드와 전체 화면 전환
- F7: MSAA 모드 순환
- F12: 스크린샷
- Pause: 게임을 일시 정지하고 어두워진 화면 위에 **일시 정지**를 표시합니다. Pause, `ESC`, `ENTER`로 다시 진행합니다.
  오프라인에서만 됩니다. 집회소에 있거나 헌터 검색이 켜져 있을 때, 게임을 저장하는 중에는 아무 일도 하지 않습니다.
  키는 조작 > 키 설정의 **일시 정지**에서 바꿉니다(`[Controls] PauseKey`)

## 설정

키보드에서는 F1, 컨트롤러에서는 `Plus`+`Minus`(`Start`+`Select`)로 설정 메뉴를 열 수 있습니다.

모든 설정은 `mhguxx-relink.ini`에도 있으며, 각 설정 위에 설명 주석이 달려 있습니다. 자세한 내용:
[docs/SETTINGS_UI.md](docs/SETTINGS_UI.md).

<details>
<summary><b><code>mhguxx-relink.ini</code> 섹션별 전체 설정</b></summary>


- `[Display]`: `Mode` (Borderless / Fullscreen / Windowed), `Resolution`, `RenderResolution`(3D 해상도),
  `AspectRatio`(Auto는 창을 따릅니다. 16:10 이상으로 넓으면 창을 채우고, 그보다 좁으면 16:10에 검은 띠가 생깁니다), `FOV`
  (1.0 = 게임 기본값), `UIAnchor`(Center는 울트라와이드 화면에서 HUD를 가운데 16:9 영역에 두고, Edges는 양옆
  가장자리로 펼칩니다). 창은 게임을 마지막으로 닫았을 때의 위치와 크기(`Resolution`을 바꾸기 전까지)로 같은 모니터에서 열리며(전체 화면도 마찬가지), F11 / Alt+Enter로 바꿔 둔 창 모드나 전체 화면도 그대로입니다(`Mode`를 바꾸기 전까지).
  이 위치는 `mhguxx-relink.ini` 옆의 `window.txt`에 저장됩니다(프로그램이 창 위치를 정할 수 없는 Wayland 제외)
- `[Anti-aliasing]`: `MSAA` (Off / 2x / 4x / 8x), `FXAA` (On / Off), `FXAAMode` (Original / 3_11: GU의 FXAA 대신
  FXAA 3.11을 사용해 텍스처가 더 선명합니다. 기본값 Original)
- `[Upscaler]`: `FSR` (Off / On, 기본값 Off), `Method` (FSR3 / SGSR2, 기본값 FSR3), `FSRQuality` (NativeAA / Quality / Balanced / Performance /
  UltraPerformance), `Sharpness`. FSR을 켜면 MSAA와 FXAA를 대신합니다. SGSR 2는 Adreno GPU용 Qualcomm의 모바일 업스케일러입니다. 자세한 내용: `docs/FSR-PORT.md`, `docs/SGSR2-PORT.md`
- `[Graphics]`: `DrawDistance` (마을과 집회소의 사람들을 얼마나 멀리까지 그리는지: 1 = 게임 기본값,
  2 = 두 배, 0.5 = 절반, 0 = 제한 없음. 최대 10)
- `[HDR]`: `HDR` (Off / On, 기본값 Off: HDR 디스플레이에서 네이티브 HDR10 또는 scRGB 출력. 이 게임용 RenoDX HDR 모드를
  이식한 것입니다. 먼저 시스템 디스플레이 설정에서 HDR을 켜세요), `PeakBrightness`, `GameBrightness`,
  `UIBrightness`(니트), `ToneMapper` (Vanilla / None / RenoDRT), `GammaCorrection` (Off / 2.2 / BT.1886),
  `Exposure`, `Highlights`, `Shadows`, `Contrast`, `Saturation`, `HighlightSaturation`, `Flare`, `Bloom`,
  `UnclampedScene`, `HDRFormat`(ini 전용). FSR을 끈 상태로 사용하세요. 자세한 내용: [docs/HDR.md](docs/HDR.md)
- `[Performance]`: `FPS` (30~240), `VSync` (Off / On / Smooth. On은 설정 메뉴의 "낮은 지연"으로, 찢어짐이 없고 지연도 적지만 FPS가 모니터 주사율과 같으면
  가끔 끊길 수 있습니다. Smooth("부드러움")는 모든 프레임을 차례대로 표시해 그 FPS에서 화면이 가장 안정적이지만 지연이 한 프레임
  늘어납니다. 모니터 주사율보다 높게 설정할 때는 VSync를 끄세요), `ShaderPrewarm`
  (On / Off: 시작할 때 게임의 모든 셰이더를 백그라운드에서 변환해, 처음 나타날 때 검게 그려지는 것을 줄입니다.
  이 때문에 첫 실행 때 로고가 나오는 동안 약 20초가 걸리며, cache 폴더에 약 340MB가 필요합니다). exe 옆의 `pipelines.list`에는
  자주 가는 지역에서 쓰이는 셰이더 조합이 들어 있습니다. 사전 컴파일을 켜면 이것들도 백그라운드에서 준비되므로, 그 지역에 처음
  들어갈 때 표면이 잠깐 검게 보이지 않습니다. MSAA Off 기준으로만 만들어져 있으며, 나머지는 여전히 처음 필요할 때 준비됩니다.
  더 많이 기록하는 방법: [docs/PIPELINE_LIST.md](docs/PIPELINE_LIST.md). `LoadingIndicator` (On / Off: 게임이
  시작되고 셰이더를 준비하는 동안 오른쪽 아래에 표시되는 "Loading" 상자. ini 전용이며 설정 메뉴에는 없습니다)
- `[Controls]`: `FaceButtons` (Position / Label), `MenuConfirm`(설정 메뉴의 확인 버튼),
  `BackgroundInput` (On / Off: 위키를 앞에 띄워 놓은 경우처럼 게임 창이 백그라운드에 있어도 컨트롤러가 계속
  작동합니다. 기본값 On), `ComboInputWindow` (Lenient / Strict: 수렵피리의 X+A 같은 입력에서 게임이 두 번째 버튼을
  얼마나 기다리는지. 기본값인 Lenient는 프레임 레이트와 상관없이 30fps일 때만큼 기다리고, Strict는 고정된 프레임 수만큼
  기다리므로 프레임 레이트가 높을수록 짧아집니다)
- `[Mouse]`: `MouseSensitivity` (1 = 기본값, 0.1~10)
- `[Multiplayer]`: `Port`, `Join`(LAN 밖에 있는 호스트의 주소), `Server`(인터넷 집회소용 집회소 서버:
  비워 두면 기본 서버 `hub.mekcck.online`, `Off` = 사용 안 함, 또는 `host[:port]`), `Key`(매치메이킹 키: 같은 키를 쓰는 플레이어끼리만
  서로의 집회소를 볼 수 있습니다. 비워 두면 공개), `SyncSmallMonsters`,
  `ShareUrgentCredit`(기본값 On: 다른 사람이 수주한 긴급 퀘스트를 클리어하면 나도 클리어한 것으로 인정됩니다. 단, 그 퀘스트가
  나에게도 해금되어 있어야 합니다), `ShareDeviantCredit`(기본값 On: 이명 특수 허가 퀘스트도 마찬가지이며, 다음 레벨도
  나에게 해금됩니다)
- `[Monster HP]`: 집회소 퀘스트에서 헌터 1~4명일 때의 몬스터 체력과 부위 내구도(경직, 부위 파괴, 절단) 배율, 그리고 퀘스트별 예외(기본값: 모두 1,
  원래 게임과 동일). F1 메뉴의 재조정(Rebalanced) 버튼은 0.74, 1, 1.26, 1.48로 설정합니다. 이는 Monster Hunter Rise의 1, 1.35, 1.7, 2 배율을
  적용하되 2인 헌터일 때를 게임 자체 체력으로 삼은 값입니다. 집회소에서는 집회소를 만든 플레이어의 값을 사용합니다
- `[Village Quests]`: `VillageQuestsInHub` (기본값 On), `HubHP` (기본값 1.5: 집회소에서 수주한 마을 퀘스트는
  몬스터 체력과 부위 내구도에 먼저 이 값을 곱한 뒤 `[Monster HP]` 배율을 곱합니다)
- `[Quest Rewards]`: `HoldASend` (기본값 On: 퀘스트가 끝날 때 보상 상자의 '아이템 박스로 보내기' 화면에서 A를 길게
  누르면 아이템을 하나씩 연달아 박스로 보냅니다. 아이루 상인과 냥터 헌터즈의 상자에서도 마찬가지입니다)
- `[Discord]`: `RichPresence` (기본값 On: Discord 프로필에 현재 위치, 수렵 중인 몬스터와 맵, 집회소나 퀘스트의
  인원수가 표시됩니다. 같은 컴퓨터에서 Discord가 실행 중이어야 합니다), `ShowHunter`
  (기본값 On: 헌터 이름, HR, 무기 종류도 표시)
- `[Bonus Content]`: `BonusContent` (기본값 On), 아래 참고
- `[Audio]`: `Volume` (0~100: 게임 전체), `MuteInBackground` (On / Off, 기본값 Off: 게임 창이 백그라운드에 있을 때
  소리를 끔), `Output` (Stereo(기본값) / 5.1: 게임은 Switch의 서라운드 출력처럼 소리를 5.1로 믹스합니다.
  5.1은 서라운드 시스템으로 재생하고, Stereo는 2채널로 다운믹스합니다. 저장하면 적용), `Device` (Default(기본값):
  시스템의 기본 장치, 게임 중에 바뀌어도 따라감 / 설정 메뉴에 나오는 장치 이름: 항상 그 장치, 분리되어 있는 동안에는
  소리 없음. 저장하면 적용)
- `[Application]`: `ConfirmExit`(창을 닫기 전에 확인), 설정 메뉴의 `Language` (English /
  Spanish / 中文(중국어 간체) / 한국어 / 日本語 / Français / Deutsch / Русский / 繁體中文(번체 중국어) / 梗体中文(밈 중국어, 장난용) / ไทย(태국어, 메뉴 항목만 번역되고 긴 도움말은 영어). 처음 실행하는 플레이어는 시스템 언어가 이 중 하나면 그 언어로,
  아니면 English로 설정되며, 저장된 Language는 항상 유지됩니다. 중국어, 한국어, 일본어, 러시아어 글리프는 프로그램 옆의 `mhguxx-relink-cjk.otf`에서, 없으면 시스템 글꼴(Android: Noto Sans CJK)에서 가져옵니다. 모드가 romfs
  `nativeNX/forge/fonts/MHGU-CJK.ttf`로 자체 글꼴을 넣을 수도 있습니다), `ButtonIcons` (Xbox / Switch /
  PlayStation), `Theme` (Hunter(기본값) / Gold / Blue: 설정 메뉴의 색상),
  `MenuScale` (50~200%), `Updates` (Ask / Auto / Off: `mhguxx-relink-updater`의 동작. "최신 버전
  유지" 참고). 마우스로 설정 메뉴 위쪽(탭 부분)을 드래그하면 옮길 수 있고, 오른쪽 아래 모서리의 손잡이를 드래그하면
  크기를 조절할 수 있습니다. 메뉴 옵션 > 메뉴 고정(Attach menu)을 누르면 원래 자리로 돌아갑니다.

</details>

## 멀티플레이

LAN이나 VLAN에서는 별도 설정 없이 바로 작동합니다. 같은 네트워크에 있는 다른 집회소가 자동으로 보입니다.

게임에는 제가 운영하는 LDN 서버도 미리 설정되어 있습니다(직접 호스팅할 수 있는 서버 소프트웨어도 이 저장소에 포함되어 있습니다). 기본적으로 게임 내 "Local Wireless" 옵션을 사용하면 다른 온라인 플레이어와 집회소를 볼 수 있습니다.

친구나 미리 모인 그룹과만 플레이하고 싶다면 F1 메뉴에서 매치메이킹 키를 설정하세요. 매치메이킹 키를 설정한 사람들은 같은 키를 쓰는 사람끼리만 서로 볼 수 있습니다.

직접 LDN 서버를 호스팅하려면 [server/original/README.md](server/original/README.md)를 참고하세요. 집회소 서버에 연결할 수 없으면 화면 위쪽에 알림이 표시됩니다. LDN 서버는 가능한 한 24시간 내내 켜 두려고 합니다.

### 연합 허브 서버

[server/original/](server/original/)의 원본 Go 서버([빌드 및 실행](server/original/README.md))와 함께, 저장소에는 [server/federated/](server/federated/)에 Go, Python/asyncio, Rust/tokio로 구현한 연합 허브 서버가 있습니다. 게임과 통신하는 프로토콜은 원본 서버와 같게 유지하면서 **MHGF v3**를 추가합니다: TLS 제어 평면, 서명된 서버 광고, 피어 발견(`PEERS3`), 그리고 릴레이를 대비책으로 둔 직접/홀펀칭 연결을 통해 서로 다른 허브 서버의 플레이어가 서로의 집회소를 찾아 참가할 수 있습니다(지원하는 다섯 게임이 같은 게임 포트를 공유합니다). [server/README.md](server/README.md), [docs/FEDERATION.md](docs/FEDERATION.md), [docs/FEDERATION-V3.md](docs/FEDERATION-V3.md), 릴리스 노트 [docs/RELEASE-V3.md](docs/RELEASE-V3.md)를 참고하세요. 연합 서버는 MEKCCK / MHRelink가 작성했으며 저장소의 MulanPSL-2.0 라이선스를 따릅니다. 원본 허브 서버의 MIT 고지는 `THIRD_PARTY_NOTICES`에 보존되어 있습니다.

친구와 함께 플레이할 때는 LDN 서버 없이도 멀티플레이를 할 수 있습니다. 호스트는 해당 포트(기본값 39500 TCP/UDP)를 포워딩해야 하고, 모든 클라이언트는 .ini 파일에 호스트의 IP 주소를 설정해야 합니다. (`Join = xxx.xxx.xxx.xxx`)

멀티플레이는 "Local Wireless" 옵션을 선택하세요. 이 포트는 근처에 있는 Switch가 무선으로 연결된 것처럼 동작하기 때문입니다. 온라인 옵션은 사용할 수 없으며, 필요하지도 않습니다.

### 세션 코드와 친구

이 기능들은 이를 지원하는 집회소 서버가 필요합니다(기본 서버가 지원합니다). F1 메뉴의 친구 탭에서 사용합니다:

- **세션 코드**: 직접 호스팅한 집회소마다 `ABCD-EFGH` 같은 코드가 부여됩니다. 이 코드를 공유하면 다른 사람이 **코드로 참가**(Join by code)에 입력해 바로 집회소에 참가합니다. 매치메이킹 키가 있든 없든 참가되며, 퀘스트 중이라면 마을로 돌아온 뒤 참가합니다. 실패하면 10분 동안 Join Hub(집회소 목록) 맨 위에 그 집회소가 표시됩니다. 항목에서 확인(Confirm)을 누르면 코드가 복사됩니다.
- **친구**: 집회소에 있으면 다른 헌터들이 그곳에 표시됩니다. 한 명에게 확인(Confirm)을 누르면 **친구 요청**을 보내고, 상대는 같은 페이지에서 수락하거나 거절합니다(알림이 표시됩니다). **친구 코드**(`ABCD-EFGH-JKMN-PQRS`)를 아무에게나 알려 주고, 상대의 코드는 **친구 추가**(Add a friend)로 등록할 수도 있습니다. 서로를 추가하면 상대가 온라인인지 집회소에 있는지 보이고, 집회소에 있는 친구에게 확인을 누르면 코드를 입력한 것처럼 그 집회소에 참가합니다. 게임 자체도 서로를 친구로 인식하므로, '친구 제외(Exclude Friends)' 패스코드가 걸린 집회소에도 친구는 들어올 수 있습니다. 친구가 집회소를 열거나(**친구 집회소 알림**) 온라인에 접속하면(**친구 접속 알림**) 알림을 받을 수 있으며, 두 알림 모두 기본값은 꺼짐입니다.
- **친구 요청**(기본값 On): 거절한 요청은 게임을 재시작할 때까지, 또는 직접 그 플레이어를 추가하기 전까지 거절된 상태로 남습니다. 이 설정을 끄면 요청을 전혀 받지 않으며, 친구 코드도 집회소에서 공유되지 않지만 다른 사람을 코드로 추가하는 것은 여전히 가능합니다.
- **친구 제거**: 삭제한 친구는 삭제 목록(`friends.txt`)에 남아, 직접 다시 추가하기 전까지 친구 요청이 돌아오지 않습니다. 상대 게임의 친구 목록에서도 내가 빠집니다(최신 집회소 서버 기준).
- **Discord**: Rich Presence가 켜져 있으면, 자리가 남은 집회소에 있을 때 Discord 친구가 내 프로필의 "Join"으로 참가할 수 있습니다.
- **최근 만난 사냥꾼**: 세이브 폴더의 `recent-players.txt`에 집회소에서 만난 사냥꾼의 시간, 친구 코드, 이름이 최신순으로 저장됩니다. 상대가 나갔거나 게임이 비정상 종료된 뒤 다시 찾을 때 유용합니다. 에뮬레이터 사용자와 **친구 요청**을 끈 사용자는 기록되지 않습니다. 이 파일에는 다른 사람의 친구 코드가 있으니 공개하지 마세요.
- 친구 코드와 친구 목록은 `mhguxx-relink.ini`가 아니라 세이브 폴더(`friends-id.bin`, `friends.txt`)에 저장되므로 설정을 공유해도 이 정보는 공유되지 않습니다. 세이브를 옮길 때 친구 코드를 유지하려면 `friends-id.bin`을 함께 옮기세요.

### 에뮬레이터와 크로스플레이 (실험적)

Ryujinx / Ryubing 사용자, 그리고 suyu, yuzu, Eden, Citron 등 멀티플레이 룸 기능을 유지한 포크 사용자와도 함께 플레이할 수 있습니다. 아직 실험적인 기능입니다. 에뮬레이터의 서버 소프트웨어로는 테스트했지만, 실제 에뮬레이터 플레이어와 실제로 수렵하며 테스트하지는 않았습니다. 문제가 생기면 `log.txt`를 첨부해 [이슈를 등록](https://github.com/MHRelink/MHGUXX-Relink/issues/new/choose)해 주세요.

먼저 알아 둘 점:
- 크로스플레이는 F1 메뉴의 네트워크 페이지에 있는 에뮬레이터 크로스플레이 항목이나, `mhguxx-relink.ini`의 `[Multiplayer]` 아래(아래 설정)에서 설정합니다. 변경 사항은 재시작 후 적용됩니다.
- 에뮬레이터 플레이어를 포함해 모두 게임 버전 1.4.0이어야 합니다.
- 에뮬레이터 플레이어가 있는 집회소에서는 이 포트의 추가 기능(소형 몬스터 동기화, 체력 배율)이 꺼집니다. 이 포트를 쓰는 플레이어만 이해할 수 있는 기능이기 때문입니다.

**가장 쉬운 방법: 이 포트를 쓰는 플레이어 한 명이 모든 것을 호스팅합니다.** 호스트는 게임에 내장된 서버를 켭니다:

```ini
RyuServe = On        ; Ryujinx / Ryubing 플레이어용 (TCP 포트 30456)
RoomServe = On       ; suyu, yuzu, Eden, Citron... 플레이어용 (UDP 포트 24872)
RoomPassword =       ; 선택 사항: 룸 비밀번호
```

이 서버들은 Local Wireless 플레이가 열려 있는 동안에만 실행되므로, 호스트는 평소처럼 집회소를 만드세요. 인터넷으로 플레이하려면 호스트가 해당 포트를 포워딩하거나, 모두 Radmin 같은 VPN을 사용하세요. 그다음:
- **Ryujinx 플레이어**는 LDN 서버를 호스트의 주소(포트 30456)로 설정하고 Local Play에서 집회소를 검색합니다.
- **suyu / Eden / Citron 플레이어**는 호스트 IP의 포트 24872에 있는 멀티플레이 룸에 접속합니다(룸 비밀번호가 있다면 함께 입력합니다).
- **이 포트를 쓰는 다른 플레이어**는 `RyuServers = <호스트 주소>`를 설정하면 집회소 검색(Search Hubs)에 그 집회소가 표시됩니다.

두 서버를 모두 켜면 Ryujinx 플레이어와 룸 플레이어가 모두 같은 집회소에서 플레이합니다.

**이미 있는 서버 사용하기:**
- `RyuServers = host[:port], ...`: 로비가 집회소 검색에 표시될 Ryujinx LDN 서버(기본 포트 30456).
- `RyuHost = host`: 내가 만든 집회소가 그 서버에 만들어지므로, 그 서버의 Ryujinx 플레이어가 참가할 수 있습니다.
- `RoomServer = host[:port]`와 `RoomHost = On`: suyu 방식의 멀티플레이 룸에 대해 같은 역할을 합니다(기본 포트 24872). `RoomName`은 룸에서의 내 이름, `RoomPassword`는 룸 비밀번호입니다.
- `RyuHost`와 `RoomHost`를 함께 쓰면 Ryujinx 플레이어와 룸 플레이어가 모두 참가할 수 있는 집회소 하나가 만들어집니다.
- 이 용도로 Ryujinx 자체의 공개 LDN 서버는 사용하지 마세요. 그 서버는 Ryujinx 사용자를 위한 것입니다. 직접 Ryujinx LdnServer를 운영하거나, 그냥 `RyuServe`를 사용하세요.

**알아 두면 좋은 점:**
- Ryujinx 플레이어와 비공개 그룹으로 플레이하려면 `RyuPassphrase`를 `Ryujinx-` 뒤에 정확히 16진수 8자리를 붙인 값(예: `Ryujinx-1a2b3c4d`)으로 설정하고, Ryujinx 플레이어도 같은 값을 입력하게 하세요. 그 밖의 값은(오타도 포함) 패스프레이즈가 없는 것으로 처리되어 로비가 **공개**됩니다. Ryujinx도 같은 방식으로 동작합니다.
- Ryujinx 플레이어와 룸 플레이어가 함께 있는 집회소는 테스트가 가장 덜 되어 있습니다. 그런 집회소에서 이상한 일이 생기면(예: 퀘스트에서 플레이어끼리 서로 보이지 않음) Ryujinx 플레이어만 있거나 룸 플레이어만 있는 집회소를 사용해 보세요.
- 누군가 크로스플레이 집회소를 나갔다가 다시 들어온 뒤 상황이 이상해지면 새 집회소를 만드세요.

## 클라우드 저장(MHGU CLOUD)

이 빌드에는 **MHGU CLOUD**도 포함되어 있습니다. Windows와 Linux에서는 이 설정 메뉴 안의 클라우드 저장 패널이고, Android와 HarmonyOS 휴대폰에서는 전체 화면 클라우드 저장 페이지입니다. 세이브를 로컬 ZIP으로 백업하고 JianguoYun(Nutstore) WebDAV에 업로드·목록 조회·다운로드·복원하며, MHGU와 3DS MHXX 세이브를 양방향으로 변환합니다. 로컬 보관 파일은 `MHGUCloud/archives`에 저장됩니다(Windows와 Linux는 `save_0` 옆, Android와 HarmonyOS 휴대폰은 선택한 파일 폴더 안). 복원 시 캐릭터 슬롯 세 개를 모두 바꾸며, 백업을 끄지 않는 한 현재 세이브를 먼저 백업합니다.

- 설정 메뉴에서 엽니다: **F1**(또는 `Plus`+`Minus`) → 화면(Display) 페이지 맨 위의 **MHGU CLOUD**. Windows와 Linux에서는 메뉴 위에 MHGU CLOUD 패널을 그리고, Android와 HarmonyOS 휴대폰에서는 MHGU CLOUD 화면을 엽니다.
- **Connection settings**(연결 설정)에서 JianguoYun 로그인 이메일과 "MHGU CLOUD"용으로 만든 애플리케이션 비밀번호(Nutstore 웹 → 계정 정보 → 보안 → 서드파티 앱)를 입력하고 저장한 뒤 연결을 테스트하세요. 자격 증명은 Windows 자격 증명 관리자 / Linux 로컬 파일(`$XDG_CONFIG_HOME/mhguxx-relink/cloud.conf`, 기본값 `~/.config/mhguxx-relink/cloud.conf`, 권한 `0600`, 평문) / Android Keystore / HarmonyOS 보안 저장소(HUKS)에 보관되며 `mhguxx-relink.ini`에는 기록되지 않습니다. Linux에서는 이 파일에 "덮어쓰기 전 백업" 설정도 저장되며 내용이 로그에 기록되지 않습니다. **Clear saved credentials**(저장된 자격 증명 지우기)를 누르면 이 파일이 삭제되고 입력란을 비우며, `MHGU_CLOUD_CONFIG_DIR` 환경 변수로 디렉터리를 바꿀 수 있습니다(테스트용).
- **먼저 MHGU 세이브를 만든 뒤**, 복원하거나 덮어쓰기 전에 게임 타이틀 화면으로 돌아가세요. 업로드·다운로드·복원 중에는 게임에 들어가거나 저장하지 마세요. Windows와 Linux에서는 처음 사용 전에 Nutstore 드라이브 루트에 `MH存档` 폴더를 만들고 그 안에 `MHGU`, `MHXX` 폴더를 만드세요. Android와 HarmonyOS는 첫 업로드 때 `MHGU`를 자동으로 만듭니다.
- **Windows**는 `mhguxx-relink.exe` 옆에 `mhgu_cloud.dll`이 있어야 하며, 이를 빌드하려면 Cargo(Rust stable)가 필요합니다. 일반 빌드와 릴리스 아카이브가 함께 넣어 줍니다. **Linux**는 같은 패널과 Rust 라이브러리를 사용합니다. 빌드는 `libmhgu_cloud.so`를 `mhguxx-relink` 옆(`build/libmhgu_cloud.so`)에 만들고, `make dist`는 라이선스(`licenses/`의 `MHGUCloud-ThirdParty.txt`)와 함께 이를 포함합니다. Rust stable과 Cargo도 필요합니다. **Android**는 해당 화면과 네트워크 라이브러리(`android/libs/`)가 이미 포함되어 있습니다. **HarmonyOS 휴대폰**은 클라우드 저장 페이지와 WebDAV 클라이언트가 HAP 런처(`ohos/mhgu-hap`, `Cloud.ets` / `WebDav.ets`)에 내장되어 있으며, 세이브 후 업로드 제안도 동일하게 제공합니다. 이 자동 제안은 계속 Android와 HarmonyOS 휴대폰에서만 제공되며, Linux에서는 패널에서 수동으로 백업·업로드합니다.
- 모든 플랫폼은 클라우드에 업로드할 때 `Relink_<folder>_<timestamp>.zip` 파일 이름을 사용합니다. 클라우드 목록을 읽는 쪽은 접두사로 필터링하지 않으므로 XTH가 업로드한 `OHOS_*`, `Android_*`, `PC_*` 아카이브와 접두사가 없는 예전 `.zip` 파일도 계속 목록에 표시되며 다운로드·복원할 수 있습니다.
- 전체 안내(폴더 규칙, 각 작업 설명, 보관 위치, 빌드 및 오프라인 검사 명령, 모바일 WebDAV 목록 호환성 테스트)는 [cloud/README.md](cloud/README.md)에 있습니다. 이 기능은 저장소의 MulanPSL-2.0 라이선스를 따르며, 작성자 표시(MEKCCK, NovemLaurant, CLOUD integration)는 `THIRD_PARTY_NOTICES`에 보존되어 있고, 서드파티 의존성 고지는 [cloud/licenses/](cloud/licenses/)에 있습니다(릴리스에는 `licenses/`에 `MHGUCloud-ThirdParty.txt`로 포함). 개인 세이브나 계정 자격 증명을 저장소에 올리지 마세요.

## 보너스 콘텐츠

기본적으로 릴리스의 `bonus` 하위 폴더에는 모든 무료 온라인 콘텐츠(이벤트 퀘스트, 아이템 팩, 오토모 아이루)가 들어 있는 세이브 데이터가 포함되어 있으며, 게임을 두 번째로 실행할 때 내 세이브 데이터로 복사됩니다.

원하지 않는다면 `BonusContent = Off`로 설정하거나 `bonus` 하위 폴더에 세이브 데이터를 넣지 마세요. 원한다면 대신 자신의 세이브 데이터를 넣어도 됩니다. 이 포트는 해당 보너스 콘텐츠가 이미 있으면 복사하지 않습니다.

## 모드

모드를 설치하려면 모드 폴더를 `mods\`에 넣으세요. 제거하려면 그 폴더를 삭제하면 됩니다. 모드는 시작할 때 게임 위에 덧씌워집니다.
- romfs 모드(게임 데이터를 교체하거나 추가하는 파일)는 모드 폴더 안에서 찾으며,
  `atmosphere\contents\0100770008DD8000\romfs` 구조도 인식합니다.
- 여러 모드가 같은 게임 아카이브(예: `resident_eng.arc`)를 포함하면 각 모드가 게임 원본에서 바꾼 항목만
  적용되므로, 같은 아카이브 안의 서로 다른 파일을 바꾸는 모드끼리는 함께 작동합니다. 두 모드가 같은 항목을 바꾸면
  로드 순서상 뒤에 오는 모드가 우선하며, 로그에 그 사실이 기록됩니다("changes ..., which an earlier mod changed too"). 모드는
  알파벳 순서로 로드됩니다. 순서를 직접 정하려면 한 줄에 모드 폴더 이름 하나씩 적은 `mods\load_order.txt`를 만드세요. 그러면
  목록에 있는 모드만 그 순서대로 로드됩니다. 병합된 아카이브는 `cache\arcmerge\`에 보관됩니다.
- 부분 `.arc` 파일도 지원합니다(교체할 항목 하나만 들어 있는 `.arc` 파일도 작동합니다). 항목은 내부 이름과 형식으로 게임의 항목과 대응되며,
  아카이브 버전은 게임과 같아야 합니다(17). 게임의 항목을 하나도 포함하지 않는 아카이브는 여전히 원본 전체를
  대체합니다.
- 설정 메뉴의 **모드** 탭에서는 파일을 편집하지 않고도 이 작업을 할 수 있습니다. 모드 폴더 목록을 보여 주고, 각 모드를 켜거나
  끄고, 위아래로 옮기며, 저장을 누르면 `mods\load_order.txt`를 작성합니다(재시작하면 적용됩니다. 나중에 추가한 모드도
  끄기 전까지는 목록에 있는 모드 뒤에 로드됩니다. 끈 모드도 순서상 자리는 유지됩니다). 또한 모드를 비교해 같은 게임 파일을 바꾸는 모드들(그리고
  둘 중 어느 쪽이 사용되는지)을 보여 주고, 가장 많은 파일을 바꾸는 모드를 앞에 두는 추천 순서를 적용할 수 있습니다.
- exefs 패치(`.pchtxt`, `.ips` / IPS32)는 데이터와 코드 모두에 적용됩니다. 게임 코드는 미리 컴파일되어 있으므로,
  패치가 바꾼 함수는 대신 인터프리터에서 실행됩니다(조금 느려지지만 그 함수만 해당됩니다). 모드 자체의 코드
  모듈(`exefs\subsdk1` 등,
  [MH4U Port](https://github.com/Scrimas/MH4U-port-to-MHGU)처럼)도 로드되어 인터프리터에서 실행됩니다. 무엇이 패치되고
  로드되었는지는 로그(`[mods]` 줄)에 기록됩니다.
- Forge 플러그인(`romfs\nativeNX\plugins\`의 `.nro`)을 로드합니다. Forge 자체 로더(Forge와 Forge 플러그인이 들어 있는
  모드에 포함된 `exefs\subsdk9`)는 필요 없으며 건너뜁니다. 이 포트가 플러그인을 직접 실행하기 때문입니다. 플러그인 설정이 있는 Forge 메뉴는
  Insert 키 또는 조작 > 키 설정에서 **Forge 메뉴**로 지정한 키(`[Controls] ForgeMenuKey`. Num Lock이 꺼져 있으면 숫자 키패드 0도
  Insert로 쓰입니다. 모드에 포함된 Forge 자체 `config.ini`로는 여전히 `[log] level`을 설정할 수 있습니다)로 열거나,
  컨트롤러만 있을 때는 설정의 모드 탭 맨 아래에 있는 **Forge 메뉴 열기**로 엽니다.
  너무 작아서 읽기 어렵다면 같은 곳의 **Forge 메뉴 크기**로 키울 수 있습니다(`[Application] ForgeMenuScale`, 50~300%).
  메뉴 안에서는 마우스, 키보드, 컨트롤러를 사용할 수 있습니다. 컨트롤러에서는 게임 메뉴에서 취소에 쓰는 버튼(Forge 창에서
  더 취소할 것이 없을 때) 또는 Start + Back으로 닫습니다. 열려 있는 동안 게임은 컨트롤러 입력을 받지 않습니다. 창 위치는
  `forge_imgui.ini`에 저장됩니다.
- 모드 제작자를 위해: 이 포트는 Forge API 외에도 모드에 마우스 기능을 제공합니다. `forge_input_getMouse`(1280x720
  화면 기준 포인터와 버튼), `forge_input_getMouseMove`(이동량. 수렵 카메라가 마우스를 쓰고 있을 때도 사용 가능),
  `forge_input_setMouseFree`(모드 자체 메뉴가 열려 있는 동안 마우스 캡처 해제), 그리고 키 설정 기능으로 `forge_input_setKeybind`(플레이어 설정을
  바꾸지 않고 한동안 `[Keybinds]` 항목에 다른 키를 지정), `forge_input_getKeybind`,
  `forge_input_getModKeybind`(모드가 어떤 항목에 지정한 키가 있다면 그 키), `forge_input_getKeyPressed`(방금 누른 키의 이름.
  모드 자체 키 설정 메뉴용)를 제공합니다. 설정 메뉴에는 모드가 어떤 항목을 가지고 있는지 표시됩니다. `runtime/forge.c`를 참고하세요.
- 해상도, FPS 제한 해제, 연결 수정 모드는 필요 없습니다. 이 기능들은 이 포트에 포함되어 있습니다.

**모드를 구할 수 있는 곳:**

- [MHGURecomp-Mods 저장소](https://github.com/Oddity-git/MHGURecomp-mods)
- [MHGU GameBanana](https://gamebanana.com/mods/games/17088)

**모딩 자료:**
- [MHGU-Modding 위키](https://github.com/RTHKKona/MHGU-Modding/wiki)
- [Fexty's Forge](https://github.com/Fexty12573/forge)

### Runtime Mods (RM API: Lua / WASM / native)

신뢰할 수 있는 모드를 `mod.ini`와 함께 `runtime_mods/<id>/`에 넣고 게임을 다시 시작하세요. Lua, 네이티브 모듈, WASM은 Relink의 내장 등록 기능을 함께 사용합니다. `mhgu-sdk.nro`는 필수가 아니지만 기존 플러그인과 함께 그대로 두어도 됩니다. 함께 사용하기 전에 저장 폴더 전체를 백업하고 같은 테이블에서 ID가 겹치지 않도록 하세요.

[기능 목록(영어)](README.en.md#runtime-mods-rm-api-lua--wasm--native): 무기, 수렵 스타일, 수기, 장비, 가공점, 몬스터, 보상, 퀘스트, 맵 등. 사용자 지정 동작은 기본적으로 오프라인 전용입니다. `sync`는 다른 플레이어에게 애니메이션만 보여 주며 전투 상태 전체를 동기화하지 않습니다.

[docs/RUNTIME-MODS-API.md](docs/RUNTIME-MODS-API.md), [docs/RUNTIME-MODS-GUIDE.md](docs/RUNTIME-MODS-GUIDE.md),
[docs/RUNTIME-MODS-STATUS.md](docs/RUNTIME-MODS-STATUS.md), [docs/RUNTIME-MODS-ROADMAP.md](docs/RUNTIME-MODS-ROADMAP.md),
[docs/RUNTIME-MODS-NATIVE-ABI-POLICY.md](docs/RUNTIME-MODS-NATIVE-ABI-POLICY.md), [docs/RELEASE-P2-PREVIEW.md](docs/RELEASE-P2-PREVIEW.md), [docs/P2-HELP-WANTED.md](docs/P2-HELP-WANTED.md).

### 모드 제작자를 위한 안내

모드를 개발하는 방법에 대한 지침은 [모드 제작 가이드](modmaker-guidance.md)(영어)를 참고하세요.

## 엔진 모듈

엔진 모듈은 게임이 아니라 포트 자체를 확장하는 네이티브 프로그램입니다(예: 다른 업스케일러). 모드나 Forge 플러그인과는
다르며, **게임과 같은 권한으로 실행되므로 신뢰할 수 있는 것만 설치하세요**. 직접 요청하지 않으면 아무것도 로드되지
않습니다. 모듈 폴더를 `engine_modules\`에 넣고, `engine_modules\enabled.txt`에 그 폴더 이름을 한 줄에 하나씩
추가하세요. 로드된 항목은 `log.txt`에 기록됩니다. 모듈 제작자를 위한 자세한 내용: [docs/ENGINE-MODULES.md](docs/ENGINE-MODULES.md).

모드 제작자분들께: 게임 모드는 엔진 모듈이 아니라 항상 Forge 플러그인(또는 데이터 모드)으로 만들어 주세요. Forge로 게임에서
거의 모든 것을 할 수 있고, Forge 플러그인은 Switch와 에뮬레이터에서도 동작합니다. 엔진 모듈은 다른 업스케일러나 Steam 친구
연동처럼 포트에서만 의미가 있는 기능을 위한 것입니다([자세히](docs/ENGINE-MODULES.md#use-forge-for-game-mods)).

런처와 모드 관리자는 게임의 종료 코드로 게임이 정상 종료되었는지 충돌했는지, 그리고 충돌이 게임, 포트, Forge 플러그인, subsdk 모드, 엔진 모듈 중 어디에서 일어났는지 알 수 있습니다: [docs/EXIT-CODES.md](docs/EXIT-CODES.md).

## 치트

치트는 F1 메뉴에서 설정할 수 있습니다. `cheats/` 하위 폴더에 .txt 파일을 넣어 직접 설정할 수도 있습니다.

모든 치트는 기본적으로 켜진 상태로 시작하지만 F1 메뉴에서 끌 수 있습니다. GU용 치트 코드라면 에뮬레이터에서와 같은 방식으로 작동할 겁니다. 파일 하나에 치트를 몇 개든 넣을 수 있으며,
각 치트는 대괄호 안의 이름으로 시작합니다:

```
[Skill points x2]
04000000 000DFAB4 E1A00080
```

- 설정 메뉴(F1)의 치트 탭에서 치트를 하나씩 켜고 끌 수 있습니다. 저장을 누르면 바로 적용됩니다. 치트 파일을 추가, 수정, 삭제한 내용은 다음에 설정 메뉴를 열 때 반영됩니다.
- 파일을 삭제하지 않고 끄려면 파일 이름 앞에 `_`를 붙이세요.
- 게임 코드를 바꾸는 치트도 작동하지만, 그런 치트를 하나 쓸 때마다 *아주* 약간의 성능 저하가 있을 수 있습니다. 대부분의 치트 코드에서는 신경 쓸 정도가 아닙니다.
- `log.txt`에는 불러온 치트와 읽지 못한 치트가 기록됩니다.
- `extras\cheats\`에 예시 치트가 몇 가지 있습니다. [더 많은 치트는 MHGU Modding 위키의 Cheat Codes 페이지를 확인하세요.](https://github.com/RTHKKona/MHGU-Modding/wiki/Cheat-Codes)
    - 이 저장소의 브레이브 납도(Valor Sheathe) 치트는 MHGU Rebalanced가 설치되어 있지 않으면 아무 효과가 없습니다.
- 멀티플레이에서 치트 코드를 사용한다면 다른 플레이어에게 **꼭** 알리고, 어떤 코드를 쓰는지도 알려 주세요. 매너를 지켜 주세요.

## 소스에서 빌드하기

빌드할 때 본인의 게임 사본에서 게임 코드를 리컴파일합니다. 이 저장소에는 게임 코드나 데이터가 전혀 들어 있지 않으므로, 먼저 추출한 게임 파일이 필요합니다(위 참고).

### 1. 도구 (Windows)

1. [MSYS2](https://www.msys2.org/)를 `C:\msys64`에 설치하세요.
2. **MSYS2 UCRT64** 셸에서 컴파일러와 라이브러리를 설치하세요:

   ```bash
   pacman -S --needed make git diffutils \
     mingw-w64-ucrt-x86_64-clang mingw-w64-ucrt-x86_64-lld mingw-w64-ucrt-x86_64-pkgconf \
     mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-libusb mingw-w64-ucrt-x86_64-shaderc \
     mingw-w64-ucrt-x86_64-nasm mingw-w64-ucrt-x86_64-vulkan-headers mingw-w64-ucrt-x86_64-vulkan-loader \
     mingw-w64-ucrt-x86_64-vulkan-memory-allocator \
     mingw-w64-ucrt-x86_64-opus
   ```

   FFmpeg(게임 동영상용)는 설치하지 않습니다. 첫 빌드 때 소스를 다운로드해 동영상에 필요한 작은 부분만
   실행 파일에 넣어 빌드합니다(아래 "FFmpeg" 참고). SDL3도 설치하지 않습니다. 첫 빌드 때 SDL 릴리스를
   다운로드해 libusb와 함께 `SDL3.dll`을 빌드합니다. MSYS2의 SDL3 패키지에는 libusb가 없는데 Switch 2
   컨트롤러에 필요하기 때문입니다(`SDL3=system`을 쓰면 MSYS2 패키지를 대신 사용합니다).

3. Windows용 [Python](https://www.python.org/) 3.10 이상을 설치하세요. 그런 다음 저장소 폴더에서 명령 프롬프트를 열고
   도구용 가상 환경을 만드세요(Makefile은 `tools\venv`가 있으면 그것을 사용합니다):

   ```bat
   py -3 -m venv tools\venv
   tools\venv\Scripts\pip install -r tools\requirements.txt
   ```

4. Windows 또는 Linux의 MHGU CLOUD 저장 패널을 쓰려면 [Rust](https://rustup.rs/) stable(Cargo 포함)을 설치하세요.
   Windows의 UCRT64 셸과 Linux 빌드 환경 모두에서 `cargo`가 실행되어야 합니다. Windows 빌드는 `cloud/pc`를
   `mhguxx-relink.exe` 옆의 `mhgu_cloud.dll`로 컴파일하고, Linux 빌드는 `mhguxx-relink` 옆의 `libmhgu_cloud.so`로
   컴파일합니다([cloud/README.md](cloud/README.md) 참고).

### 2. 리컴파일 및 빌드

UCRT64 셸의 저장소 폴더에서, `exefs\`와 `romfs\`가 들어 있는 폴더에 게임 파일을 둔 상태로([설치](#설치)
참고):

```bash
make gen GAME=/c/path/to/game      # 게임 코드를 C로 변환해 generated/에 저장 (~300 MB)
make -j4 GAME=/c/path/to/game      # 모두 컴파일해 build/에 저장
```

첫 전체 빌드는 시간이 좀 걸립니다(4코어 Haswell에서 `-j4`로 약 8분. 코어가 더 많으면 `-j`를 더 높게). 이후
빌드는 바뀐 부분만 다시 컴파일합니다.

`make`는 `build\`를 바로 실행할 수 있는 게임 폴더로 만들며, 그 밖의 것은 넣지 않습니다(컴파일러 자체 파일은
`obj\`로 갑니다):
- `mhguxx-relink.exe`: 런타임
- `mhgugame.dll`: 리컴파일된 게임 코드
- 이들이 필요로 하는 MSYS2 DLL
- `mhgu_cloud.dll`: MHGU CLOUD 저장 패널의 Rust 라이브러리(exe 옆에서 로드됩니다. [클라우드 저장](#클라우드-저장mhgu-cloud) 참고).
  Linux 빌드에서는 대신 `build/libmhgu_cloud.so`를 만듭니다.
- `data\exefs`와 `data\romfs`: 게임 파일에 대한 하드 링크이므로 디스크 공간을 추가로 차지하지 않습니다.

다른 폴더에서 플레이하려면 `build\`의 내용을 그곳에 복사하세요. 그 폴더를 업데이트할 때는 위에 덮어쓰면 됩니다(`data\`가
이미 있다면 건너뛰어도 됩니다). 빌드에는 설정, 캐시, 모드, 로그가 절대 들어가지 않으므로
`mhguxx-relink.ini` 등은 그대로 유지됩니다. 또는 `run-game.bat`을 실행하세요. 설정, 캐시, `mods\`, `log.txt`를
`run\`(`MHGU_HOME`)에 두고 `build\mhguxx-relink.exe`를 실행하므로 `build\`가 깨끗하게 유지됩니다.
`build\mhguxx-relink.exe`를 직접 실행해도 되지만, 그러면 이 파일들이 `build\`에 기록됩니다.

유용한 타깃과 옵션:

- `make test-lift`: 게임 명령어 수천 개로 리컴파일러를 Unicorn CPU 에뮬레이터와 비교해 검증합니다.
- `make clean`: 컴파일된 파일(`obj\`와 `build\`의 프로그램 파일)을 삭제합니다. `build\data`는 유지합니다.
- `GENARCH=-march=x86-64-v3`: 기본값인 SSE4.2(`-march=x86-64-v2`) 대신 AVX2 + FMA(Haswell 이상)로 게임 코드를
  컴파일합니다. 지금까지의 테스트에서는 눈에 띄게 빠르지 않았습니다.
- `FFMPEG=system`: FFmpeg 라이브러리를 빌드하는 대신 시스템의 것을 링크합니다(아래 참고).
- `SDL3=system`: SDL3를 빌드하는 대신 시스템의 것을 링크합니다(Windows: MSYS2의 것, Switch 2 컨트롤러는 지원하지 않음).
- Linux: `SHADERC=system`: shaderc를 빌드하는 대신 시스템의 것을 링크합니다(Linux 참고).

### FFmpeg

게임 동영상은 H.264 비디오와 AAC 오디오로 된 MP4 파일입니다. 첫 빌드 때 FFmpeg 소스
(`third_party/ffmpeg/`, SHA-256으로 검증하는 고정 릴리스)를 다운로드해 MP4 리더와 두 디코더만
`obj/`에 빌드하고 실행 파일에 링크합니다. FFmpeg를 따로 설치하거나 함께 배포할 필요가 없으며,
Linux 빌드는 FFmpeg 버전에 상관없이(설치되어 있지 않아도) 어떤 배포판에서든 실행됩니다. 이를 위해 `curl`이 필요하고, FFmpeg의
빠른 x86 코드를 쓰려면 `nasm`이 필요합니다(없으면 FFmpeg가 일반 C 코드를 사용하며, 이 동영상들에는 충분히 빠릅니다). 처음 한 번만
몇 분 걸립니다. FFmpeg는 LGPL 2.1이며, 라이선스는 `build/licenses/`에 들어갑니다.

`make FFMPEG=system`은 배포판 패키지처럼 시스템의 avformat / avcodec / avutil(FFmpeg 5.1 이상)을 대신
링크합니다. 이렇게 만든 빌드는 그 FFmpeg 버전에서만 실행됩니다.

### 릴리스 만들기

<details>
<summary>관리자용: 릴리스 빌드 및 게시</summary>

`make dist VERSION=<릴리스 태그>`는 해당 버전으로 모든 것을 빌드하고 배포용으로 패키징합니다:

```bash
git fetch --tags                          # (릴리스 사이의 빌드가 마지막 릴리스를 알 수 있도록)
make dist VERSION=0.10.4 BONUS=<보너스 세이브의 system 파일 경로>
```

Windows에서는 `dist\Windows-MHGUXX-Relink.0.10.4.zip`이, Linux(또는 WSL에서 `B=build-linux O=obj-linux`로)에서는
프로그램의 실행 권한이 유지되는 `dist/Linux-MHGUXX-Relink.0.10.4.tar.gz`가 만들어집니다. 각 파일에는 폴더 하나가 들어 있으며,
그 안에 `mhguxx-relink(.exe)`, `mhgugame.dll` / `.so`, `mhguxx-relink-updater(.exe)`, 함께 배포하는 DLL(Windows) / `libmhgu_cloud.so`(Linux), `licenses\`,
`bonus\system`(`BONUS`에서 가져오며, 없으면 비워 둠), 빈 `data\`, `mods\`, `cheats\` 폴더가 있습니다. 게임의 파일이나
빌드 폴더의 설정, 캐시, 모드는 절대 들어가지 않습니다. `make dist`는 각 아카이브의 SHA-256을 출력합니다. 마지막 `make gen` 이후
`tools/gen.py`나 다른 변환기 소스가 바뀌었다면 중단되니, 먼저 `make gen`을 실행하세요.

Windows에서 Android SDK가 설치되어 있으면([docs/research/android.md](docs/research/android.md) 참고) `make dist`는
이어서 `dist\Android-MHGUXX-Relink.0.10.4.apk`도 만듭니다. arm64 전용이며, `pipelines.list`, `licenses`, `touch-icons`,
MHGU CLOUD 화면(`android/libs/` 포함)과 보너스 세이브가 들어 있고 릴리스 키로 서명됩니다. `ANDROID_DIST=`를 지정하면 APK를 만들지 않습니다. Android는 설치된 앱과 같은 키로 서명된
업데이트만 설치하므로, 모든 릴리스에 그 키가 필요합니다: `%USERPROFILE%\.android\mhguxx-relink-release.keystore`와
그 옆의 `mhguxx-relink-release.keystore.pass`에 든 비밀번호. 둘 다 백업해 두고 릴리스를 만드는 모든 PC에
복사하세요. 키가 없으면 `make dist`가 중단되며, 스스로 새 키를 만들지는 않습니다. 새 키를 쓰면
플레이어가 먼저 앱을 제거해야 하고, 제거하면 게임 파일과 세이브가 삭제됩니다. (`make PLATFORM=android
release-key`로 한 번 만들었습니다.)

아카이브(와 APK/HAP)는 저장소나 GitHub Releases가 아니라 우리 **netdisk**에 업로드하세요. 저장소는 소스 전용으로
유지하며, netdisk 재전송이 개발 비용 유지에 쓰입니다. 패키지 버전은 태그와 맞추세요. 이 빌드에는 GitHub
릴리스/자동 업데이터 흐름을 사용하지 않습니다.

버전은 `git describe --tags`에서 나옵니다. 태그와 정확히 일치하지 않는 빌드(`0.10.3-4-gabc1234`)는 개발
빌드이므로 릴리스로 배포하지 마세요.

`make`는 배포본에 반드시 포함해야 하는 모든 것으로 `licenses\`를 채웁니다: 이 프로젝트의 `LICENSE.txt`(MulanPSL-2.0),
`THIRD_PARTY_NOTICES.txt`(서드파티 고지, 업스트림 및 원 기여 출처 표시, 함께 컴파일된 코드), FFmpeg 라이선스, 그리고 Windows에서는 함께 배포하는 DLL과 링크된 라이브러리의 바탕이 되는
MSYS2 패키지들의 라이선스. MHGU CLOUD의 서드파티 의존성 고지는 `MHGUCloud-ThirdParty.txt`로 배포됩니다(APK의 `assets/licenses/`에도 들어 있습니다). `licenses\README.txt`에는 이것들의 버전과 정확한 소스가 있는 위치가 적혀 있으며,
그중 LGPL DLL(SDL3가 사용하는 libusb)의 소스에 대한 서면 제공 약속도 들어 있습니다. 이 약속은 릴리스를
게시하는 사람이 하는 것이므로, 해당 소스를 3년간 보관하세요(거기 적힌 MSYS2 주소가 사본 하나입니다).

exe는 첫 실행 때 `mods`와 `cheats` 폴더, ini를 만듭니다. 그다음 플레이어가 위에서 설명한 대로 자신의 `data\`를
추가합니다.

</details>

### Linux

릴리스에는 네이티브 Linux 빌드가 포함되어 있습니다(Windows 빌드도 Proton / Wine에서 실행됩니다). Makefile은 `uname -s`가
Windows가 아니면 `runtime/platform/linux.c`를 선택하며, 나머지는 모두 공통입니다. `make`, `git`, `clang`, `lld`, Python 3.10 이상,
Rust stable과 Cargo(Linux MHGU CLOUD 패널용 `libmhgu_cloud.so`를 빌드합니다. `make`가 자동으로 빌드합니다) 외에 다음이 필요합니다:

- Vulkan 로더와 헤더, 그리고 FFmpeg 빌드를 위한 `curl`과 (선택) `nasm`(위 "FFmpeg" 참고. FFmpeg 패키지는
  필요 없습니다)
- `cmake`와 SDL이 데스크톱에서 사용하는 것들의 개발 파일: X11(Xcursor, Xext, Xfixes, Xi, Xrandr,
  Xss, Xtst 포함), Wayland(wayland-protocols, libxkbcommon, libdecor), PipeWire, PulseAudio, ALSA, libudev, D-Bus,
  libusb(Switch 2 컨트롤러용. 컨트롤러를 연결하면 SDL이 시스템의 libusb-1.0.so.0을 불러옵니다).
  FFmpeg처럼 첫 빌드 때 SDL3와 shaderc(glslang, SPIRV-Tools 포함)의 고정 릴리스를 `third_party/`에 다운로드해
  SHA-256으로 검증하고 정적으로 링크하므로, 둘 다 없는 배포판(Ubuntu 24.04에는 SDL3가 없습니다)에서도 게임이 실행되며,
  릴리스에는 glibc, libstdc++, Vulkan 로더 외에 아무것도 필요 없습니다. SDL은 실행할 때 여전히 시스템에서 X11 / Wayland와
  오디오 서버를 불러오며, 시스템에 같은 버전 이상의 SDL3가 있으면(새 컨트롤러 지원, 수정 사항) 게임은 그쪽을 사용합니다.
  어느 쪽을 쓰는지는 `log.txt`에 기록되며(`[ui] SDL ...`), `MHGU_SDL=bundled`로 내장된 것을 쓰게 할 수 있습니다. 이 과정은 처음 한 번만
  몇 분 걸리며, SDL이 위 항목 중 하나를 찾지 못하면 빌드가 중단됩니다(`SDL3_NEED`). `make SDL3=system SHADERC=system`은
  배포판 패키지처럼 시스템의 `libSDL3.so.0` / `libshaderc_shared.so.1`을 대신 링크합니다.
- `third_party/vk_mem_alloc/`의 `vk_mem_alloc.h`(3.4.0). Makefile이 이 경로를 include 경로에 넣습니다(컴파일러가
  기본으로 찾는 위치에 헤더를 설치하는 배포판 패키지도 똑같이 작동합니다).
- 치명적 오류 대화 상자용 `zenity` 또는 `kdialog`. 둘 다 없으면 메시지는 평소처럼 터미널과
  `log.txt`에 출력됩니다.
- 업데이터용: 빌드할 때는 zlib 헤더, 실행할 때는 `libcurl.so.4`(curl)가 필요합니다. SteamOS와 일반적인
  데스크톱 배포판에는 들어 있습니다. 업데이터는 libcurl을 직접 불러오므로, 없으면 그냥 게임을 실행합니다.

```bash
python3 -m venv tools/venv && tools/venv/bin/pip install -r tools/requirements.txt
make gen GAME=../mhgu/game       # 위와 같이: exefs/와 romfs/가 들어 있는 폴더
make -j8 GAME=../mhgu/game
cd build && ./mhguxx-relink
```

`build/`는 Windows와 똑같이 게임 폴더가 됩니다: `mhguxx-relink`, 리컴파일된 게임 코드인 `mhgugame.so`,
MHGU CLOUD 패널용 라이브러리인 `libmhgu_cloud.so`, 게임 파일에 대한 하드 링크인 `data/`만 있고 그 밖에는 없습니다. ini, 캐시,
`mods/`는 실행할 때 그 옆에 기록됩니다(`MHGU_HOME=<폴더>`로 지정하면 대신 그곳에 기록됩니다). 세이브는
`$XDG_DATA_HOME/MHGUXX-Relink/save`(기본값 `~/.local/share/MHGUXX-Relink/save`)에 저장됩니다. Windows 빌드가 `%APPDATA%` 아래에
두는 폴더와 같은 구조이므로, 세이브를 옮기려면 `save_0`을 복사하면 됩니다.

Windows에서는 WSL의 Arch Linux(`wsl --install -d archlinux`)로 Windows 체크아웃에서 바로 Linux 빌드를 만들 수 있으며,
별도의 폴더에 빌드하므로 Windows 빌드에는 영향이 없습니다:

```bash
pacman -Syu --needed make git clang lld python cmake vulkan-headers vulkan-icd-loader nasm vulkan-swrast \
    libx11 libxcursor libxext libxfixes libxi libxrandr libxss libxtst wayland wayland-protocols libxkbcommon \
    libdecor pipewire libpulse alsa-lib systemd-libs dbus libusb rust opus
mkdir -p /usr/local/include/vma && cp /mnt/c/msys64/ucrt64/include/vma/vk_mem_alloc.h /usr/local/include/vma/
make -j16 B=build-linux O=obj-linux     # 저장소에서, /mnt/c/... 아래
```

Arch에는 `vk_mem_alloc.h` 패키지가 없습니다. MSYS2의 것(3.4.0)이 Windows 빌드가 사용하는 헤더입니다. `build-linux/data`에는
사본을 하나 더 두는 대신 게임 파일에 대한 링크를 둘 수 있습니다(`ln -s /mnt/c/.../exefs build-linux/data/exefs`, `romfs`도 마찬가지로 한 뒤
`touch build-linux/data/.complete`). WSLg 창에서 실행할 수도 있지만 느립니다. WSL 자체 Vulkan 드라이버(dzn, Direct3D 12 위의
Vulkan)는 렌더러의 파이프라인 레이아웃을 만들지 못하므로, `VK_DRIVER_FILES=/usr/share/vulkan/icd.d/lvp_icd.json`으로
Mesa의 소프트웨어 드라이버를 사용하세요. WSLg에서는 마우스를 캡처할 수 없고(클릭은 버튼으로 작동합니다), 스크린샷이
검게 나옵니다.

## 저장소 구조

| 폴더 | 내용 |
| --- | --- |
| `tools/` | 리컴파일러: `lifter.py`(ARM → C), `neon.py`(NEON / VFP), `gen.py`(모듈 전체), `nso.py`, 테스트 및 분석 도구 |
| `runtime/` | 호스트 측: CPU 상태, 커널과 스레드, Switch 서비스(`services/`, `hle/`), 네트워킹(`net/`), Vulkan 기반 NVN 그래픽 API(`nvn/`), 설정, 입력, 모드, 터치 조작과 Windows/Linux 클라우드 패널 |
| `updater/` | `mhguxx-relink-updater`: GitHub 릴리스 업데이터. 우리 컴파일 빌드는 netdisk로 배포하므로 사용하지 않습니다 |
| `docs/` | `STATUS.md`: 진행 상황, 설계 메모, 리버스 엔지니어링 결과, 디버그 옵션; `TOUCH-CONTROLS.md`, `FEDERATION.md`, `FEDERATION-V3.md`, `RELEASE-V3.md`, `SETTINGS_UI.md` |
| `android/` | Android 앱: 매니페스트, Java 액티비티(MHGU CLOUD 화면과 `mhsave` 변환기 포함), `android/libs/` 클라우드 JAR, APK 빌드(`apk.mk`) |
| `ohos/` | HarmonyOS(OHOS) 포트: 런타임 빌드 규칙(`ohos/ohos.mk`), HAP 런처 프로젝트(`ohos/mhgu-hap/`), 빌드/서명 스크립트, 검증·파리티 기록(`ohos/docs/`, `docs/PORT-OHOS-MIGRATION.md`, `docs/PARITY-ANDROID-OHOS.md`) |
| `server/` | 온라인 멀티플레이용 집회소(LDN) 서버: `server/original/`(원본 Go 서버, [빌드 및 실행](server/original/README.md))과 `server/federated/`(Go·Python·Rust MHGF v3 연합 구현); 개요는 [server/README.md](server/README.md) |
| `cloud/` | MHGU CLOUD: Windows/Linux 데스크톱 Rust 패키지(`cloud/pc`), Android/HarmonyOS 구현, Java 변환기와 테스트, `cloud/licenses/` 의존성 고지, [cloud/README.md](cloud/README.md) 안내 |
| `tests/` | 게임 파일이 필요 없는 호스트 전용 테스트(설정, 설정 메뉴, 번역) |
| `third_party/` | 함께 빌드되는 라이브러리의 고정 소스(SDL3, shaderc, FFmpeg, ImGui, FSR) |
| `extras/` | `cheats/`: 플레이어가 자신의 `cheats` 폴더에 복사할 수 있는 치트 파일, `pipelines.list`, `touch-icons/`: 32세트 터치 조작 아이콘(GPL-3.0-only, [docs/TOUCH-CONTROLS.md](docs/TOUCH-CONTROLS.md) 참고) |

## 라이선스

이 저장소의 MHGUXX-Relink(클라우드 저장 기능 `cloud/`와 연합 허브 서버 `server/federated/` 포함)는 Mulan Permissive
Software License, Version 2(MulanPSL-2.0, `LICENSE`)를 따르며, Copyright (c) 2026 MEKCCK입니다. 이 저장소는
[morerokk/MHGURecomp](https://github.com/morerokk/MHGURecomp)의 포크이며, Copyright (c) 2026 Rokk(원래 MIT
라이선스로 공개)의 원본 업스트림 MIT 고지는 `THIRD_PARTY_NOTICES`에 보존되어 있습니다. MHGU CLOUD 기능은
MEKCCK과 NovemLaurant (CLOUD integration)이 작성했고, 연합 허브 서버는 MEKCCK / MHRelink가 작성했으며 원본 허브
서버(Copyright (c) 2026 Rokk)를 기반으로 합니다. 중간 참가 기능과 Android 클라우드 저장 개선 및 자동 클라우드 저장
제안은 XTH가 만든 MHGU-Xth 0.2.6에서 허가를 받아 각색했으며, XTH 출처 표시와 함께 MulanPSL-2.0으로 배포됩니다.
이들의 출처 표시는 `THIRD_PARTY_NOTICES`에 보존되어 있으며, 이 파일에는 원본 업스트림 프로젝트와 원본 허브 서버의 MIT 고지도 함께 보존되어 있습니다. 서드파티 코드(LAS Recomp, Forge, cimgui, Dear ImGui,
AMD FidelityFX SDK(FSR 3.1), FSR-Vulkan 및 클라우드 의존성)는 자체 라이선스를 유지하며 `THIRD_PARTY_NOTICES`와
`cloud/licenses/`에 수록되어 있습니다. 이 라이선스는 게임이나 게임 코드에는 적용되지 않으며, 빌드로 만들어지는
리컴파일된 게임 코드(`mhgugame.dll` / `mhgugame.so`)에도 적용되지 않습니다. `extras/touch-icons`의 터치 아이콘 세트는
별도의 저작물로 Copyright (C) 2026 MEKCCK, MHRelink, GPL-3.0-only(`extras/touch-icons/LICENSE`)이며, `official*`
세트의 무기 그림은 CAPCOM 소유로 그 라이선스에 포함되지 않습니다. 앱 아이콘(`extras/icon/app-icon-h.svg` 및 이를
래스터화한 파일)은 Copyright (C) 2026 MEKCCK, MHRelink 소유이며 GPL-3.0-only(`extras/icon/LICENSE`,
`extras/icon/README.md` 참고)로 배포됩니다. MulanPSL-2.0 코드와는 별개의 저작물입니다.

## 법적 고지

이 프로젝트는 Capcom 또는 Nintendo와 제휴 관계가 없으며, 이들의 승인을 받지 않았습니다. Monster Hunter는 Capcom의 상표입니다.
이 저장소에는 게임 코드, 데이터, 키가 들어 있지 않으며, 빌드는 사용자가 제공한 사본에서 이를 읽습니다. 게임을 구매해
개발사를 응원해 주세요.
