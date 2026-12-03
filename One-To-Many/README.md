# one to many

TRACE, TILT and TWIST are modulators. TANGLE is an instrument. TRACE can receive Link Audio when SYNC is installed and Link Audio receive is enabled.

[Download devices and manual (ZIP)](https://raw.githubusercontent.com/VolkerJunginger/OP-1/main/One-To-Many/One-To-Many-1.0.zip) · [English manual (PDF)](https://raw.githubusercontent.com/VolkerJunginger/OP-1/main/One-To-Many/One-To-Many-1.0-Manual-EN.pdf) · [Device page and credits](https://volkerjunginger.github.io/OP-1/one-to-many.html)

| Device | Version | Function |
| --- | --- | --- |
| TRACE | 1.0.6 | Five envelope followers derived from live audio. |
| TILT | 1.0.1 | Five LFOs with shared rate spread and phase rotation. |
| TWIST | 1.0.1 | Five LFOs with smooth random morphing and wavefolding. |
| TANGLE | 1.0.0 | Four-oscillator polyphonic instrument with tilt, rotation, random morphing and fold. |

## Modulation update

Internal modulation depth now scales to the travel available in each direction. TRACE delay uses only the available upward travel. TILT, TRACE and TWIST were tested on the original OP-1.

## TRACE 1.0.6

TRACE uses the OPUS input callback for microphone and FM radio from the first valid block. With
SYNC 2.0.10 or newer routing Link Audio to Tape/Sampler, choose **MIC**
on TRACE's ENV page to follow the built-in microphone while Tape/Sampler
receives the audio from Live. The parallel microphone route was verified
on the original OP-1.

## Installation

Use the original Teenage Engineering OP-1 with firmware 246 and OPUS. TRACE requires OPUS Core 2.69 or newer. Delete older copies from the mods folder and restart the OP-1. Reconnect in disk mode, copy the .opmod files into the mods folder, eject and restart. Enable the devices in OPUS.

## Credits

Developed by Volker Junginger / ESC_CODE. Thanks to LizardMan and the OPUS contributors. See the [full credits and licenses](https://volkerjunginger.github.io/OP-1/one-to-many.html#credits).

[Device build sources](One-To-Many-1.0-Source.zip)
