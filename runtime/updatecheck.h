// In-game update notice (runtime/updatecheck.c): while the game runs, ask GitHub for the latest release and show a
// notice when it is newer than this build. Nothing is downloaded or installed here; the updater does that.
#pragma once
void update_check_start(void);  // main.c, once (a thread; no-op on Android/OHOS and development builds)
