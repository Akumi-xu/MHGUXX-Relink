# Android input fixes: IME text entries and controller axes (run220)

Two Android-only input-loss reports from players, the code paths behind them, and the fixes. Neither is a
Linux/Windows regression; both are in the Android IME/controller boundary (plus the actions layer's response to a
stuck text entry).

## 1. Online Hub: most buttons dead, only the map works, restart needed

**Report**: Android, online Gathering Hall (Hub/bar), physical controller: character cannot move, most buttons do
nothing, only L2/ZL (map) still works; game not frozen; turning networking off or rejoining does not recover; only
restarting the game helps. Happens 2–3 times a day with no fixed trigger.

**Mechanism**:
1. Online Hub text entry (Chat etc., the game's inline keyboard) goes through `runtime/hle/swkbd.c`:
   `InlineKeyboard::Appear` sets `ik_state = 3` and `textinput_begin()`. On Android `textinput_update()` then
   starts SDL text input and the system IME (`SDL_StartTextInput`).
2. The player dismisses the IME with Back / swipe down / tapping outside. SDL emits
   `SDL_EVENT_SCREEN_KEYBOARD_HIDDEN`. Previously only `overlay.cpp` consumed it, and only for the host settings
   menu; for the **game's** entry nothing cancelled it. The game's inline keyboard has no visible host UI of its
   own, so `textinput_active()` stayed true, `swkbd.c` waited in `ik_state = 3` for an Enter/Cancel that never came.
3. In `host_input_update`, `typing = textinput_active()`; `act_update(..., suppress = typing && !chat_active())`
   made `act_sample` return an all-zero action set. `input_view.c`'s `act_view()` then cleared every
   action-managed button bit in the gameplay/menu/town words (`(ew & ~managed) | 0`).
4. Raw-word readers bypass `act_view` (documented in `docs/GAME-ACTIONS.md`: title ZL+ZR, options L+R, R3), so a
   button read outside the action view could still work while every managed button and stick-driven action was
   dead (the report's surviving map button is such a raw/outside-act_view read). The game's inline-keyboard state
   ignores sticks. Leaving online/reconnecting does not touch the host text state; only a restart clears it.

**Fix**:
- `runtime/host_input.c`: on Android, a `SDL_EVENT_SCREEN_KEYBOARD_HIDDEN` while `textinput_active()` records a
  timestamp; `host_input_update` cancels the entry (`textinput_key(TI_CANCEL)`) if it is still active 150 ms
  later, and logs `[input] screen keyboard hidden while a game text entry was open: cancelling the entry`.
  The grace period matters: an IME Enter/Done can hide the keyboard and set `TI_ENTER` in the same interval;
  `TI_CANCEL` has higher priority in `textinput_poll`, so cancelling immediately could turn a confirm into a
  cancel. If the game already ended the entry (`textinput_active()` false), nothing is cancelled. Text entry
  open/close is now logged too: `[input] text entry open (Plus confirms, B cancels)` / `closed`.
- SDL Java patch (`android/sdl_java_patch.py`, see below): `SDLActivity` always reports the screen keyboard as
  shown. `isAcceptingText()` can race the first frame and leave SDL's `screen_keyboard_shown` false, in which case
  `SDL_SendScreenKeyboardHidden()` would never emit the hidden event that triggers the cancel.

## 2. “Reset game actions” then the physical right stick is dead

**Report**: Android: after pressing **Reset game actions** in the settings launcher, the physical controller's
right stick stops working; enabling touch controls makes the right stick work, disabling breaks it again; reinstall
does not help.

**Code audit (no reset → axes path)**:
- `settings_panel.cpp` `act.reset` only does `memset(p.dev, 0, sizeof p.dev)` and sets
  `layout = ACT_LAYOUT_AUTO`; Save runs `act_save()` (which replaces only `[Actions*]` sections), then
  `act_use_profile()` and `input_view_apply()`.
- `actions.c` only rewrites engine **button** bits (`0xFFFF` union of `ew_of_btn`). The sticks are not actions
  (`docs/GAME-ACTIONS.md`); left/right stick axes go straight from `host_input_update` → `input_set` →
  `NpadFullKeyState`. Nothing in reset/`act_save`/`act_view` writes `lx/ly/rx/ry` or `[Controls]`/`[Touch]`.
- Linux real-game checks with the reset-equivalent profile (`[Actions] Enable=1 ManageMenus=1
  Scheme=Controller Layout=Advanced`) show right stick turning the hunt camera (`camstat` yaw changes) and moving
  the pause-menu selection; see `docs/evidence/p2/run220-android-ime-input-fix.txt` (commands/log).

**Android mechanism (axis-only loss)**: the bundled SDL 3.4.18 `SDLDummyEdit` is a plain upstream copy: it sets
only `setOnKeyListener(this)`. While the IME text editor has focus, Android delivers joystick axis
`MotionEvent`s (generic motion) to the focused view, not to `SDLSurface`, so all stick/trigger axes stop reaching
SDL while buttons keep working through the key listener. When the IME hides without a proper `SDL_StopTextInput`,
the dummy editor can keep focus, so sticks stay dead until the app is backgrounded/restarted. The mature Relink
fork (`.work/old-relink`) carries the exact line:
`setOnGenericMotionListener(SDLActivity.getMotionListener());` with a changelog entry for “editing text then
direction/stick input lost until switching app”.

This is the best code-level match for an axis-only right-stick loss on Android. The exact A/B (reset click ↔
touch-mode toggle) was not reproduced on this Linux host; it may be a focus/IME sequence around the settings/touch
UI, or the report may conflate the touch right stick/camera drag. On-device confirmation: if right stick recovers
after backgrounding/resuming the app, or after pressing Enter rather than Back in an entry, this focus bug is the
cause. If the problem persists after this build, capture `log.txt` around the failure (`[input] text entry`,
`screen keyboard hidden`, `[input] controller`) — the new logs show whether an entry is still open.

**Fix**: all three SDL Android Java patches live in `android/sdl_java_patch.py` and are applied to a copy of the
SDL Java sources at `obj-android/apk/sdl-java` by `android/apk.mk` (the extracted tarball is never edited
in-place; the script fails loudly if an SDL bump moves an anchor):
1. `SDLDummyEdit` constructor: `setOnGenericMotionListener(SDLActivity.getMotionListener());` so joystick axes
   still reach SDL while the IME editor owns focus.
2. `SDLSurface.onApplyWindowInsets`: when the IME becomes hidden, call `requestFocus()` so focus returns to the
   surface and axes reach SDL even if the dummy editor held it.
3. `SDLActivity.ShowTextInputTask.run`: always call `onNativeScreenKeyboardShown()` (see above; also required for
   the hidden event to fire, especially on API 29 where the insets IME branch is skipped).

## Verification (run220)

- Linux host: `make -j4` (binary relinked); no Linux/Windows behavior change (the IME block is
  `#if defined(__ANDROID__)`; Java patch is Android-only).
- Android native: `make PLATFORM=android ABI=arm64-v8a obj-android/arm64-v8a/rt/host_input.o` → rc 0 (NDK clang,
  `__ANDROID__` path compiles).
- Android Java: `android/sdl_java_patch.py` applied to all 12 SDL Java files; `javac` (JDK 21 + android-36
  `android.jar`) compiles patched SDL + app + `mhsave` Java; `make PLATFORM=android ABI=arm64-v8a
  obj-android/apk/classes.dex` rebuilds `obj-android/apk/classes.dex` with the patched classes (rc 0).
- Linux real game (previous runs): right stick hunt camera and pause-menu navigation work with actions enabled
  default and reset-style profiles, Touch on/off.
- **Not verified**: no Android device/emulator with game data was available here; the IME-hide cancel and the
  DummyEdit axis routing were not exercised on-device. The full APK was not repackaged here (only Java/dex and
  the arm64 `host_input.o` compile were rebuilt); build with `make PLATFORM=android ABI=arm64-v8a` before
  installing. `run220` evidence: `docs/evidence/p2/run220-android-ime-input-fix.txt`.
- **Android 10 (API 29) caveat**: `SDLSurface.onApplyWindowInsets`'s IME branch is API 30+; on API 29 a keyboard
  hide-button / tap-outside may not emit `SDL_EVENT_SCREEN_KEYBOARD_HIDDEN`, so the 150 ms cancel will not run.
  The `SDLDummyEdit` generic-motion fix and DummyEdit state still stop the axis loss, and B / Plus (or Back, which
  calls `onNativeKeyboardFocusLost` → `SDL_StopTextInput` → hidden) still end an entry; a path that only hides the
  IME without that callback on API 29 relies on B/Plus.
