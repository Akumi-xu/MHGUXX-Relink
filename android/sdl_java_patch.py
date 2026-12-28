#!/usr/bin/env python3
"""Patch the bundled SDL3 Android Java sources for MHGUXX-Relink.

SDL 3.4.18 is unchanged from upstream; these three small additions fix Android
input loss with the system IME (inline keyboard / chat / text entries):

  SDLDummyEdit  - while the invisible IME editor owns focus, Android delivers
                  joystick axis MotionEvents to it, not to SDLSurface: all
                  sticks/triggers stop reaching SDL while the buttons keep
                  working (the mature MHGU-Relink fork carries the same fix).
  SDLSurface    - when the IME closes, give focus back to the surface so the
                  axes reach SDL again (the dummy editor could keep it).
  SDLActivity   - report the screen keyboard as shown unconditionally: the
                  isAcceptingText() race can leave SDL's screen_keyboard_shown
                  false, so the matching HIDDEN event (used to cancel a game
                  text entry that has no visible host UI) would never arrive.

Usage: sdl_java_patch.py <sdl-java-src-dir> <dest-dir>
Copies every .java file to <dest-dir> and applies the three edits; fails if an
anchor is missing or ambiguous (so an SDL bump cannot silently lose a fix).
"""
import pathlib
import shutil
import sys


def replace_once(text, old, new, name):
    n = text.count(old)
    if n != 1:
        raise SystemExit(f"sdl_java_patch: {name}: expected 1 anchor, found {n}")
    return text.replace(old, new, 1)


def main():
    if len(sys.argv) != 3:
        raise SystemExit(__doc__)
    src, dst = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2])
    if not src.is_dir():
        raise SystemExit(f"sdl_java_patch: no SDL Java source dir {src}")
    dst.mkdir(parents=True, exist_ok=True)
    for f in src.glob("*.java"):
        shutil.copyfile(f, dst / f.name)
    p = dst / "SDLDummyEdit.java"
    t = p.read_text(encoding="utf-8")
    t = replace_once(
        t,
        "        setOnKeyListener(this);\n",
        "        setOnKeyListener(this);\n"
        "        // Joystick axes must still reach SDL while the text editor owns focus.\n"
        "        setOnGenericMotionListener(SDLActivity.getMotionListener());\n",
        "SDLDummyEdit.setGenericMotion",
    )
    p.write_text(t, encoding="utf-8")
    p = dst / "SDLSurface.java"
    t = p.read_text(encoding="utf-8")
    t = replace_once(
        t,
        "                if (mKeyboardVisible) {\n"
        "                    mKeyboardVisible = false;\n"
        "                    SDLActivity.onNativeScreenKeyboardHidden();\n"
        "                }\n",
        "                if (mKeyboardVisible) {\n"
        "                    mKeyboardVisible = false;\n"
        "                    SDLActivity.onNativeScreenKeyboardHidden();\n"
        "                    // The invisible IME editor may still own focus: without this the joystick axes stay\n"
        "                    // with it and the game loses the sticks after the keyboard closes.\n"
        "                    requestFocus();\n"
        "                }\n",
        "SDLSurface.requestFocus",
    )
    p.write_text(t, encoding="utf-8")
    p = dst / "SDLActivity.java"
    t = p.read_text(encoding="utf-8")
    t = replace_once(
        t,
        "            if (imm.isAcceptingText()) {\n"
        "                onNativeScreenKeyboardShown();\n"
        "            }\n",
        "            // Always report the keyboard as shown: isAcceptingText() can race the first frame and leave\n"
        "            // SDL's screen_keyboard_shown false, so the matching HIDDEN event (used to cancel a game text\n"
        "            // entry with no visible host UI) would never be sent.\n"
        "            onNativeScreenKeyboardShown();\n",
        "SDLActivity.keyboardShown",
    )
    p.write_text(t, encoding="utf-8")
    print(f"sdl_java_patch: patched 3 files in {dst} ({len(list(dst.glob('*.java')))} Java sources)")


if __name__ == "__main__":
    main()
