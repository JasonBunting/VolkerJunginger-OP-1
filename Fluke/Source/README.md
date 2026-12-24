# Device source

Use the Blackfin toolchain and the pinned Opus Plugin Kit for each target.

| Device | Source | Kit baseline |
| --- | --- | --- |
| FLUKE | [fluke-dual/esc.fluke](fluke-dual/esc.fluke) | [SDK 2.58](SDK-2.58.json) |
| HITS | [grip-release/Hits](grip-release/Hits) | [SDK 2.69](SDK-2.69.json) |
| FLUX | [grip-release/HitsMod](grip-release/HitsMod) | [SDK 2.69](SDK-2.69.json) |
| GRIP | [grip-release/Grip](grip-release/Grip) | [SDK 2.69](SDK-2.69.json) |

Run `python3 /path/to/plugin-kit/plugin_tool.py doctor` and use the kit's `build DEVICE_DIRECTORY --out DEVICE.opmod` command. Keep the directory structure so the devices can locate their shared transport and drum-stem headers. See each manifest for its minimum runtime core. The original 1.0 source and tests are preserved under `esc.fluke/` and `tests/`.

The original FLUKE project licence is [GPL-3.0](../LICENSE). FLUKE includes [Marbles’ MIT notice](fluke-dual/esc.fluke/LICENSE-Marbles.txt). HITS retains the upstream MIT notices in its Braids-derived sources. GRIP includes its [GPL-3.0 licence](grip-release/Grip/LICENSE).

## 2026-12-19 release source

Source checkpoint: `275076f3d5516163eacbcdfcb725478554b94374`. The public tree retains its historical layout: GRIP’s shared include and the native trace-presence include are adjusted to that layout only. The released binaries are the audited local Blackfin builds.

FLUKE 2.6.9 includes recording and LOCK changes in fluke-dual/esc.fluke and the corresponding host tests.
