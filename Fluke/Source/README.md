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
