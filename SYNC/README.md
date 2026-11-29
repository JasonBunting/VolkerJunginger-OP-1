# SYNC + FX RACK

Send microphone, line or FM radio audio to Ableton Live. Receive Link Audio in Tape/Sampler, FX RACK or TRACE, including simultaneous FX RACK and TRACE routing. Select clock and Link Audio independently in the OPUS Mods menu. SYNC requires OPUS Core 2.68 or newer.

[Download devices and manual (ZIP)](https://raw.githubusercontent.com/VolkerJunginger/OP-1/main/SYNC/SYNC-2.0.2-FXRACK-1.1.2.zip) · [English manual (PDF)](https://raw.githubusercontent.com/VolkerJunginger/OP-1/main/SYNC/SYNC-2.0-FXRACK-1.1.2-Manual-EN.pdf) · [Device page and credits](https://volkerjunginger.github.io/OP-1/sync.html)

| Device | Version | Function |
| --- | --- | --- |
| SYNC | 2.0.2 | USB MIDI, Ableton Link and Pulse clock with bidirectional Link Audio. |
| FXRACK | 1.1.2 | Live and Tape input effects and mono WAV recording. |

## Installation

Use the original Teenage Engineering OP-1 with firmware 246 and OPUS. Delete older copies from the mods folder and restart the OP-1. Reconnect in disk mode, copy the .opmod files into the mods folder, eject and restart. Enable the devices in OPUS.

## Tape input in FXRACK

Select the recording track in Tape mode. In the FXRACK Synth engine, turn the blue encoder on T1 to pick one of the other three single Tape tracks. With Tape 1 selected for recording, the choices are Tape 2, 3 and 4. If the current input becomes the recording track, FXRACK mutes it and displays **CHOOSE TAPE**.

The Tape input is taken before the track fader and works locally on the OP-1. Lower the source track in the Tape mixer to hear only the processed signal. Press the orange encoder on FXRACK T1 to record the processed output as a mono WAV.

FXRACK 1.1.2 passed the user's OP-1 test, the Blackfin build and the host suite.

## Credits

Developed by Volker Junginger / ESC_CODE. Thanks to LizardMan and the OPUS contributors. SYNC incorporates Pulse Sync, Ableton Link and lwIP. See [third-party notices](THIRD_PARTY_NOTICES.md), [license](LICENSE) and [corresponding source](SYNC-2.0.2-Source.zip).

[Device build sources](FXRACK-1.1.2-Source.zip)
