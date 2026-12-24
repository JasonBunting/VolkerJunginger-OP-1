# HITSMD 1.0.0

A 33-model drum synthesizer for the original OP-1, created by Volker Junginger / ESC_CODE. 24 pads, up to six simultaneous voices, model-specific parameters, choke groups and SRR. Requires firmware 246 and OPUS Core 2.69 or newer.

[Device page](https://volkerjunginger.github.io/OP-1/hitsmd.html) · [Installation ZIP](../docs/downloads/HITSMD-1.0.0.zip) · [English manual (PDF)](../docs/manuals/HITSMD-Manual-EN.pdf) · [Changelog](CHANGELOG.md)

## Install

Back up existing mods. Remove older HITSMD builds, eject and restart. Extract the ZIP, copy hitsmd.opmod into mods, eject and restart. Select HITSMD from the Drum engine list. HITSMD is an alternative to HITS, not a required update to the FLUKE pack.

The FLUKE mini-keyboard shows lane activity and selection; Orange push toggles Drum Hold when FLUKE is active. Companion integration is implemented for FLUX, GRIP and SYNC; physical verification of all combinations with this exact binary remains pending. See the manual for controls.

## Credits

The drum synthesis models are adapted from [MNMD](https://github.com/mmockett/OP-XY-MNMD); the [open-xy](https://github.com/etcetc000/open-xy) SDK headers are used in the port. Both upstream projects provide MIT licenses, included in the ZIP and source. Thanks to LizardMan for OPUS. HITSMD is an independent implementation and is not affiliated with Elektron or Teenage Engineering.

## Verification

Version 1.0.0 promotes 0.1.16 without changing DSP, controls, IDs or companion interfaces. HITSMD host, native UI and companion regression tests passed, and two independent Blackfin builds were byte-identical. The preceding 0.1.16 release candidate also passed 23 host suites, 94 PCM checks and 19 UI checks. Hardware testing of the exact 1.0.0 module is pending; stable six-voice drum-sum streaming was confirmed by the user on 0.1.13.
