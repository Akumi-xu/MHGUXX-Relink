<p align="center"><a href="FAQ.md">English</a> · <a href="FAQ.es.md">Español</a> · <a href="FAQ.zh-CN.md">简体中文</a> · <b>한국어</b></p>

# 자주 묻는 질문

> 이 문서는 [영어 FAQ](FAQ.md)의 번역본입니다. 내용이 서로 다르면 영어 원문이 우선합니다.

## 에뮬레이터의 세이브 데이터는 어떻게 옮기나요?

먼저 MHGUXX-Relink를 한 번 실행해 세이브 폴더를 만드세요. 세이브 폴더는 다음 위치에 있습니다.
- **Windows:** `%AppData%/MHGUXX-Relink/save/`
- **Linux:** `~/.local/share/MHGUXX-Relink/save/`
	- `$XDG_DATA_HOME`이 설정되어 있으면 `$XDG_DATA_HOME/MHGUXX-Relink/save/`에 있습니다

에뮬레이터에서 `system`과 `system_backup` 파일을 이 폴더로 복사하세요.

다시 에뮬레이터에서 플레이하고 싶다면 이 세이브 파일을 그대로 다시 복사하면 됩니다. 세이브 데이터는 MHGUXX-Relink와 에뮬레이터 사이에서 서로 호환되며, 앞으로도 항상 그럴 것입니다.

## 이전 Android 앱에서 업그레이드하려면 어떻게 하나요?

Android 패키지 이름이 `io.github.morerokk.mhgurecomp`에서 `io.github.morerokk.mhguxxrelink`로 바뀌어
MHGUXX-Relink는 별도 앱이며 이전 앱 위에 설치할 수 없습니다(이전 앱은 옆에 남습니다).

- 이전 앱이 직접 고른 **파일 폴더**(Android 탭)를 썼다면 새 앱을 설치하고 같은 폴더를 고르세요. 세이브, 모드,
  설정이 그대로 남고 이전 `mhgurecomp.ini`는 첫 실행 때 `mhguxx-relink.ini`로 바뀝니다.
- 이전 앱이 자체 앱 폴더를 썼다면 `Android/data/io.github.morerokk.mhgurecomp/files/`의 `save`, `mods`, `cheats`,
  `shots`, `bonus`, `mhgurecomp.ini`를 새 앱 폴더(`Android/data/io.github.morerokk.mhguxxrelink/files/`)나 직접
  고른 공유 폴더로 복사한 뒤 새 앱을 시작하세요. adb 또는 이전 앱의 내보내기/가져오기를 이용하세요. Android 11
  이상 파일 관리자는 `Android/data`를 볼 수 없습니다.
- 클라우드 저장 자격 증명은 앱별로 따로입니다. 새 앱에서 다시 로그인한 뒤 이전 앱을 삭제할 수 있습니다.

Windows/Linux에서는 이전 `MHGURecomp` 데이터 폴더와 `mhgurecomp.ini`가 첫 실행 때 자동으로 마이그레이션됩니다.

## 업데이트는 어떻게 받나요?

Windows에서는 `mhguxx-relink-updater.exe`(Linux에서는 `mhguxx-relink-updater`)로 게임을 실행하면 됩니다. 업데이트가 있으면 게임이 업데이트되고, 없으면 자동으로 게임이 시작됩니다. 이것을 기본 실행 바로 가기로 써도 되고, 가끔씩만 실행해도 됩니다.

업데이터는 컨트롤러를 완전히 지원하므로, 예를 들어 Steam Deck에서 게임을 실행하는 기본 방법으로 설정해 둘 수 있습니다.

Android에서는 최신 APK를 다운로드해 설치해야 업데이트됩니다.

## 친구끼리만 플레이하려면 어떻게 하나요?

F1을 눌러 설정 메뉴를 여세요(컨트롤러에서는 `Start`+`Select`/`+`+`-`). `네트워크` 탭으로 가서 매치메이킹 키를 설정하세요. 본인과 친구들이 같은 매치메이킹 키를 설정해야 합니다. 이 키가 일종의 "비밀번호" 역할을 해서 서로만 볼 수 있게 됩니다.

또는 한 명이 포트를 포워딩해서 호스트를 맡을 수도 있습니다. 네트워크 설정을 확인하세요.

## Android 버전을 하고 있는데 버튼이 없어요! 어떻게 플레이하나요?

Android와 HarmonyOS 휴대폰 버전에는 화면 터치 조작이 기본으로 켜져 있습니다: 이동 스틱, 카메라 드래그, 페이스·숄더 버튼, 단축 버튼, 6개의 선택 조합 버튼, 32세트 아이콘, 레이아웃 편집기까지 있습니다. 버튼이 보이지 않으면 설정의 터치 탭(우측 상단 톱니 버튼 또는 F1)에서 **터치 조작**이 켜져 있는지 확인하세요. 컨트롤러도 함께 쓸 수 있고, [gu-native](https://github.com/khorne-hub/gu-native)도 대안입니다. 자세한 내용: [docs/TOUCH-CONTROLS.md](docs/TOUCH-CONTROLS.md).

## HarmonyOS 휴대폰에서도 되나요? HarmonyOS PC는요?

**HarmonyOS 휴대폰은 지원됩니다**: `ohos/`의 OHOS 포트를 통해 동일한 런타임을 `libmhgucore.so`로 빌드하고(`make PLATFORM=ohos`) `ohos/mhgu-hap`의 네이티브 HAP 런처(패키지 `com.mhgu.relink.ohos`)로 실행합니다. 터치 조작, 설정, 클라우드 저장, 모드와 Android 포트의 UI 작업은 런타임을 공유하거나 맞춰져 있습니다. 빌드·서명·설치 단계와 기기 검증 기록: [docs/PORT-OHOS-MIGRATION.md](docs/PORT-OHOS-MIGRATION.md), [ohos/docs/PORT-VALIDATION.md](ohos/docs/PORT-VALIDATION.md), [docs/PARITY-ANDROID-OHOS.md](docs/PARITY-ANDROID-OHOS.md). 현재 Releases에는 Windows, Linux, Android 패키지가 올라가 있으며, HarmonyOS 휴대폰 빌드는 OHOS 툴체인으로 소스에서 빌드합니다. 게임 파일(`exefs`/`romfs`)은 여전히 직접 준비해야 합니다. **HarmonyOS PC는 연구 중이며 아직 지원되지 않습니다.**

## 에뮬레이터로 플레이하는 친구와 같이 할 수 있나요?

네. F1 설정 메뉴에 [에뮬레이터 크로스플레이](README.ko.md#에뮬레이터와-크로스플레이-실험적) 기능이 있으며, 에뮬레이터와 호환되는 서버 호스팅이 내장되어 있습니다.

MHGUXX-Relink 플레이어가 알맞은 종류의 서버를 호스팅하고, 에뮬레이터에서 그 서버에 접속하면 됩니다. 이를 위해 호스트는 포트 포워딩을 설정하거나 Radmin, tailscale 같은 가상 LAN을 사용해야 합니다.

서버를 호스팅하는 사람의 허락 없이 공개 에뮬레이터 서버에서 플레이하는 것은 피해 주세요.

### MHGUXX-Relink 플레이어와 플레이하도록 Ryujinx 설정하기

Ryujinx와 Ryubing은 이걸 짜증 날 만큼 어렵게 만들어 놨습니다. UI에서 LDN 서버를 설정할 수 없어서 config.json 파일에서 직접 설정해야 합니다.

**가능하면 MHGUXX-Relink 플레이어가 호스트를 맡고, 다음 단계를 따르세요.**

- 공인 IP를 확인하세요(예: whatismyip.com)
- 기본 포트(30456)가 TCP와 UDP 모두 내 PC로 포워딩되어 있는지 확인하세요
- 이 IP 주소와 포트를 친구들에게 알려 주세요
- 네트워크 설정(F1 메뉴)에서 `RyuServe`를 켜세요
- 게임 안에서 집회소를 만드세요

**Ryujinx 플레이어는 다음 단계를 따라야 합니다.**

- `%Appdata%\Ryujinx\Config.json`을 여세요
- `"ldn_server": ""` 항목을 찾으세요
- 이를 `"ldn_server": "xxx.xxx.xxx.xxx:30456"`으로 바꾸세요
- 게임 안에서 집회소를 검색하면 리컴프 플레이어의 집회소를 찾아 들어갈 수 있습니다

## gu-native로 플레이하는 친구와 같이 할 수 있나요?

네, [에뮬레이터 크로스플레이](README.ko.md#에뮬레이터와-크로스플레이-실험적) 기능으로 가능합니다.

MHGUXX-Relink 플레이어가 RyuServe를 호스팅하고, gu-native 플레이어는 Ryujinx 크로스플레이로 접속하면 됩니다. 이를 위해 호스트는 포트 포워딩을 설정하거나 Radmin, tailscale 같은 가상 LAN을 사용해야 합니다.

에뮬레이터용이 아닌 기본 공개 LDN 서버에서 gu-native와 함께 플레이하는 것은 현재 *불가능*합니다. 둘은 별개의 프로젝트이고 네트워크 방식도 다릅니다. MHGUXX-Relink의 기본 서버 주소를 gu-native에 넣어 보려고 하지 마세요. 작동하지 않습니다.

## 프레임레이트가 높으면 게임에 버그가 생긴다고 들었어요. 30 FPS로 고정해야 하나요?

아니요. 리컴프에는 GU의 이런 문제에 대한 수정이 내장되어 있습니다. 원하는 만큼 높게 설정하세요.

에뮬레이터에서는 [High FPS Fixes](https://gamebanana.com/mods/739130) 모드를 사용하세요. 같은 문제를 수정해 줍니다.

## 몬스터 헌터 더블 크로스(MHXX)에서도 작동하나요? / これはMHXXでも使えますか？

[대신 MHXX Recomp를 사용하세요. / 代わりにMHXXRecompを使用してください。](https://github.com/SDK1175/MHXXRecomp)

## 게임이 튕겨요 / 버그를 발견했어요!

[이슈를 등록하세요.](https://github.com/MHRelink/MHGUXX-Relink/issues/new/choose) 게임 폴더에 있는 log.txt 파일을 꼭 첨부해 주세요.

## 기능 요청은 어디에 하나요?

[이슈를 등록하세요.](https://github.com/MHRelink/MHGUXX-Relink/issues/new/choose)

## 모드는 어디서 찾을 수 있나요?

- GameBanana: https://gamebanana.com/mods/games/17088
- MHGURecomp-mods 저장소: https://github.com/Oddity-git/MHGURecomp-mods
- MHGU Mod Community Discord: https://discord.gg/mdNPWfKBXf
- 그 밖의 여러 온라인 출처

에뮬레이터에서 작동하는 모드는 MHGUXX-Relink에서도 작동합니다. 그 반대도 마찬가지로, 거의 모든 MHGUXX-Relink 모드는 에뮬레이터에서도 작동합니다.
