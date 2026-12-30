# Style routing and RMS1 motion banks on Windows

Tested on 2026-12-30 with a Windows x64 candidate based on `393755fb`, its matching locally built game library and GU 1.4.0. These were isolated, offline launches at the 60 fps setting. No game assets or save data are included.

## Reproduction

1. Install two native Runtime Mods, each registering a pass-through RMS1 controller for weapon class 7. Give A ID 59271 and a single `motion_banks` entry pointing to a synthetic LMT with clip 3 populated and clip 0 empty. Compile B with the five-function header and give it ID 59272 with no banks.
2. For both mods register a read-only `BEFORE` hook at the hunter update entry (main + `0x2a79cc`) and bind each to its own ID and argument 0. Add one unfiltered observer in A. Check the selected ID, null and off-roster queries. Log the first hit and every 32nd hit per observer.
3. With both mods enabled, start quest 229 separately with A, B and no custom style selected. Send a draw attack input and inspect the game action and dispatch logs. During A's update resolve bank 0, slot 3 more than once and read back the model bank. Check that invalid IDs, actors, indices and missing clips return `UINT32_MAX`.

## Results

| Selection | Query | Unfiltered | Filtered A | Filtered B | RMS1 update | Game action | Exit |
| --- | ---: | ---: | ---: | ---: | --- | --- | ---: |
| A | 59271 | 320 | 320 | 0 | A only | 16 / 1 | 0 |
| B | 59272 | 320 | 0 | 320 | B only | 16 / 1 | 0 |
| Stock | 0 | 320 | 0 | 0 | Neither | 16 / 1 | 0 |

Counts are the last logged milestones, not total frames. Both content registrations succeeded in all runs. Null and off-roster queries returned 0. The unfiltered observer saw B while A's filtered callback stayed silent. Both custom runs delivered request 16 / 1 to the selected controller only. Three A samples returned `0x0f03` with the same nonzero model resource and no failed checks. No hook write conflicts or suppression were reported.

The first observer used a conditional stamina path that did not run during the draw test. The table covers the per-update entry only. The synthetic clip was resolved and bound. The draw used the original game action. Visual playback of a custom animation, menu changes, live switching, multiplayer, Android and existing weapon mods were outside this check.
