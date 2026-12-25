# Optional Runtime Mods host exports: panel focus & scoped Forge companions

> **已归档（2026-12-25）**：内容已合并到 `docs/RUNTIME-MODS-API.md`；本文件仅作历史参考，不再维护。


These two exports are independent of the frozen Native API v17 table (see
`RUNTIME-MODS-NATIVE-ABI-POLICY.md`). Resolve them by name at runtime (on Windows `GetProcAddress(GetModuleHandleW(NULL), ...)`;
on Linux `dlsym(RTLD_DEFAULT, ...)`). Types are in `runtime/mod_native_scoped.h`; a missing symbol means the capability is
unavailable and an older launcher can still load the mod. Nothing in `RmHostApi` changes.

## `rm_native_panel_focus_v1` (settigs/editor foreground)

`typedef int (*RmNativePanelFocusV1)(const RmHostApi *, int handle, int focus);`

- Add an interactive panel from a settings action, then call `focus(api, handle, 1)` to request foreground. The host checks
  ownership (handle belongs to the calling mod), that the panel is active and interactive (HUD panels are not focusable) and
  returns `1` on success, `0` otherwise. The most recent request wins.
- `focus(api, handle, 0)` queries liveness; it returns `1` while the panel is still open, including while temporarily hidden.
  Clear stale handles before opening a new panel.
- F1 alternates between the editor and the Settings page while preserving the current Settings submenu (the editor's state
  stays in memory). Escape or the panel window's close control dismisses the editor and returns to Settings.
- Hidden panels are not drawn; keep persistence and cleanup in `host.frame` / shutdown callbacks rather than in panel draw.
- The host-side hook for the overlay is `int runtime_mods_ui_panel_focus(uint64_t *seq)` (returns the visible index of the
  most recently focused live panel, or `-1` when none; `*seq` is its focus sequence). Panel accessors in `runtime_mod.h`
  (`runtime_mods_ui_panel_pos/size/input/page` and `runtime_mods_ui_draw_hud`) take visible indices; `45fc1de` fixes them to
  stay by visible index after another panel (for example a HUD) closes. Handles passed to the focused export are
  mod-facing handles (1-based), not visible indices.

## `rm_native_forge_v1` (scoped Forge companions)

`typedef const RmScopedForgeV1 *(*RmNativeForgeV1)(void);`

Call it and verify a non-null table with `abi == 1` and `size >= sizeof(RmScopedForgeV1)`. **Only use this service with trusted
guest plugins.** It is a compatibility feature for Forge-ecosystem companions (for example appearance-linked weapon effect
NROs); it is not a sandbox and it cannot roll back arbitrary game writes.

Lifecycle (all calls on the game thread; owner-bound handles):

1. **`stage(api, basename, bytes, size)`** during `rmod_init`: the host copies the NRO image, reserves Forge plugin space and
   returns a positive owner-bound handle (or negative `RM_SCOPE_*` error). No guest entry point runs yet. A globally loaded
   name has priority; separate staged packages may reuse the same basename without publishing symbols to each other.
   Stage only during `rmod_init`.
2. **`asset(api, handle, guest, utf8_path)`** in `host.frame` before the first `tick`: bind an exact `app:/nativeNX/...`
   (or `rom:/...`) guest path to a trusted UTF-8 host filename; the owner resolves the filename. Matching reads through the
   supported Forge file APIs use this package's copy; close guest file handles promptly.
3. **`views(api, handle, items, count)`** optionally in `host.frame`: replace up to 12 short reads (1–64 bytes each, disjoint
   ranges) of heap data for this plugin only; `count = 0` clears all aliases. Only interpreter loads fully contained in a
   range see the alias; writes, host functions and other plugins see real memory.
4. **`tick(api, handle, seconds)`** once per `host.frame` with elapsed seconds while equipped. The first call follows Forge
   initialization conventions; later calls reuse state. `0` means success; stop on a negative result.
5. **`stop(api, handle)`** when unequipped or during shutdown. Updates and GUI callbacks cease and managed Forge hooks forward
   to their predecessors. **Code, hook entries and guest globals remain resident until process exit**; there is no hot
   unload or automatic reversal of plugin effects. Provide a resource-only fallback when this export or a required feature is
   absent.

Supported subset: frame updates, managed Forge hooks, basic input and logging, read-only asset access, and supported ImGui
entry points. Unsupported imports, static initialization arrays, TLS and NVN callbacks are rejected. See `RM_SCOPE_*` in
`runtime/mod_native_scoped.h` (`INVALID`, `DUPLICATE`, `FULL`, `UNSUPPORTED`, `VERSION`, `HOOK`).

## Review / validation notes (2026-12-24)

- Ported to master from PR #14 (`45fc1de` + `effe62a`); the PR branch also carried older superseded ABI commits
  (`rm_native_guest_arena_stats`, `rm_native_query_interface`, old `rm_native_guest_call_ex` signature). Those are **not**
  part of this change: master already has the typed `rm_native_guest_call_ex`/`rm_native_guest_call_fp_ex` (PR #8/#9) and
  guest callbacks (PR #13), so dropping the stale commits avoids a name/signature collision and keeps the 24 existing
  exports. The export list is now 26: adds `rm_native_panel_focus_v1`, `rm_native_forge_v1`.
- Linux verification (maintainer, 2026-12-25): ported to master (`204f862`), `make -j8` build OK, `make ci` **710 checks** double
  backend, valgrind **630/0**, `tools/check_host_symbols.py` 30 exports. Panel focus tests are aligned with `c9e4193`:
  `tests/native_p4_mod.c::on_page` resolves `rm_native_panel_focus_v1` via `dlsym`/`GetProcAddress` and checks liveness +
  HUD rejection + page focus (printing `native page` only on success); `test_native_p4` checks the host focus index after
  drawing the page (no guest-memory pointer bridge). `rm_native_forge_v1` runtime execution is exercised by the Windows tests from the PR author (Hunter Wardrobe /
  Anime Toon / 10 weapon NROs / outfit fixture); Forge companion execution requires trusted guest NROs and is not exercised
  on Linux in headless tests; Android/multiplayer remain untested. F1 focus UI/Windows GUI behavior inherits the author's
  Windows validation, not re-captured on Linux. Stale branch commits (arena stats/query interface/old guest_call_ex) were
  dropped in the merge to keep master's typed guest_call_ex and 24 existing exports intact.

## Latest PR state (`c9e4193`)

Author's latest PR commit `c9e4193` ("Limit the pull request to panel focus and Forge companions") trims the branch to
exactly these two features and drops the older `rm_native_guest_arena_stats`/`rm_native_query_interface`/old
`rm_native_guest_call_ex` commits; our merge (`204f862` + alignment) already matches that scope. Tests are aligned with
its cleaner approach: `tests/native_p4_mod.c::on_page` resolves `rm_native_panel_focus_v1` via `dlsym`/`GetProcAddress` and
checks liveness + HUD rejection + page focus, printing `native page` only on success; `test_native_p4` checks the host
focus index after drawing the page (no guest-memory pointer exposure). Linux: `make ci` 710 checks, valgrind 630/0.
