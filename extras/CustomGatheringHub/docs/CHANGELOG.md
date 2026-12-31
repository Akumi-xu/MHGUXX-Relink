# Changelog

## [1.0.0] - 2026-12-31

### Added
- Completed MHGU 1.4.0 / MHGUXX-Relink architecture and Gathering Hub research report (`docs/CUSTOM_GATHERING_HUB_RESEARCH.md`).
- Implemented modular C++17 Custom Gathering Hub API:
  - `Types`, `ConfigLoader` (self-contained JSON parser + schema validator), `RelinkHostBridge` (`RmHostApi` v17), `CApi` (`cgh_get_api_v1`).
  - `Hub`, `HubRegistry`, `HubManager`.
  - `SceneManager` (lifecycle state machine, duplicate load guard, online/quest/busy gating).
  - `ObjectManager` (logical registration & lifecycle tracking with honest native capability reporting).
  - `HubEvents` (10 event types, duplicate tag rejection, re-entrant safety, `std::weak_ptr` guard).
- Added Windows x64 Runtime Mod build script (`build.py`), `mod.ini`, comprehensive test suite (`tests/test_main.cpp` + `MockRelinkHost.hpp`), and runnable example (`examples/basic_hub_mod/`).
