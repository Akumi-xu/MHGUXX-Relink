// Command-line game file setup (runtime/nxinstall.cpp): the existing mhguxx-relink entry can install its own game
// files instead of shipping a second launcher. See docs/GAME-INSTALL.md.
#pragma once
#ifdef __cplusplus
extern "C" {
#endif
// base: the game's NSP or XCI; update: the 1.4.0 update NSP; keys: prod.keys; patch: optional mod zip (NULL/"" none).
// game_dir: where exefs/ and romfs/ go (usually "data"); mods_dir: where a patch zip is unpacked (usually "mods").
// Returns 0 on success, 1 on failure (the reason is in install.log and on stderr).
int game_install_cli(const char *base, const char *update, const char *keys, const char *patch, const char *game_dir,
                     const char *mods_dir);
#ifdef __cplusplus
}
#endif
