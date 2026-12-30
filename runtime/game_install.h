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
// Other launcher tools, in the same entry (no second program).
int game_install_mod_cli(const char *zip, const char *mods_dir);
int game_clean_cache_cli(const char *cache_dir);
int game_report_cli(const char *version, const char *out);
int game_check_pc_cli(void);
#ifdef __cplusplus
}
#endif
