# Contributing to MHGUXX-Relink

All sorts of contributions are welcome, from anyone. See a bug that needs fixing? A localization mistake? A new feature that might be useful? Feel free to submit it!

However, please do not submit pull requests that make it easier to "extract NSP files" or decrypt ROMs in any fashion.
These will be categorically rejected and closed. MHGUXX-Relink is only playable by bringing your own copy's `exefs` and `romfs` files, and this will not change.

## Where to start

| Want to help with | Read first |
| --- | --- |
| Native ABI V18 (identity, handshake gate, format v2/U30, platform verification) | [docs/RUNTIME-MODS-ABI-V18-HELP-WANTED.md](docs/RUNTIME-MODS-ABI-V18-HELP-WANTED.md) — current state, claimable work items W1–W12, how to claim, offline test commands, code map, red lines |
| Host menu translations (Traditional Chinese, Meme Chinese, Thai, other languages) | [docs/LOCALIZATION.md](docs/LOCALIZATION.md) — language tables, fallback chain, bundled fonts, step-by-step checklist to add a language |
| Runtime Mods / Forge coexistence / platform work | [docs/P2-HELP-WANTED.md](docs/P2-HELP-WANTED.md), [docs/RUNTIME-MODS-GUIDE.md](docs/RUNTIME-MODS-GUIDE.md) |
| Bugs and feature requests | GitHub Issues (see `.github/ISSUE_TEMPLATE/`; V18 work claims can use the "V18 task claim" template) |

## How we work

- **Claim before you build, but do not wait for permission**: pick an item from the help-wanted tables, leave a one-line note in the issue (for V18: issue #85 or a new "V18 task claim" issue) so two people do not write the same patch, then open a small PR.
- **One topic per PR**: no drive-by reformatting; no ABI/export/save/network-format changes without an issue/RFC agreement first.
- **Offline verification first**: Linux headless tests are the baseline (`make ci`; see the help-wanted guide for targeted `make test-*` targets and valgrind). If you have a Windows/Android/OHOS device, real-game results are especially valuable — put logs/screenshots under `docs/evidence/` and say exactly what was tested.
- **Be honest about scope**: mark unverified items as "offline only / not live-tested"; do not fabricate capability/report fields or claim a gate passed unless it did.
- **Update docs with code**: add a `docs/evidence/YYYY-MM-DD-<topic>.md` entry, sync `docs/RUNTIME-MODS-STATUS.md` (top snapshot), and keep `python3 tools/check_docs_links.py` at 0 broken links.
- **Localization**: UI strings must stay in the English-key tables (`runtime/settings_locale*.h`); the locale tests check coverage, format specifiers and bundled-font glyph coverage.

## Review checklist (used by reviewers and authors)

- [ ] The change is scoped, described (what / why / how verified) and linked to an issue if it is more than a trivial fix.
- [ ] `make ci` passes locally (or the PR says which target could not run and why); new logic has deterministic offline tests.
- [ ] ABI (v13 944 B / v17 992 B / v18 1016 B), the 69 host exports, `compatibility.json` schema 2 and the save/network formats are unchanged unless agreed in an issue/RFC.
- [ ] Docs: STATUS top snapshot, evidence file, relevant RFC/COMPAT/IDENTITY/HANDSHAKE/API/ROADMAP entries; docs links 0 broken.
- [ ] Boundaries are stated plainly: offline only / fake transport / live-tested, and what remains untested.
