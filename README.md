# OP-1

Tools and plugins for the **original Teenage Engineering OP-1**.

[**ESC_CODE device pages**](https://volkerjunginger.github.io/OP-1/)

## SYNC 2.5.3 and FX RACK 1.5

SYNC adds six individual drum sends for Ableton Live, including FLUKE lane mapping, and can follow Live’s transport. FX RACK processes live inputs, Tape tracks or a Link Audio return and records the result as a mono WAV. Both devices require OPUS Core 2.69 or newer on the original OP-1.

[Device page](https://volkerjunginger.github.io/OP-1/sync.html) · [Download both devices + manual](SYNC/SYNC-2.5.3-FXRACK-1.5.zip) · [Manual PDF](SYNC/SYNC-2.5-FXRACK-1.5-Manual-EN.pdf) · [Changelog](SYNC/CHANGELOG.md) · [Installation, source and credits](SYNC)

## one to many

TRACE 1.0.6 follows audio envelopes and can use the built-in microphone while SYNC routes Link Audio to Tape/Sampler. TILT 1.0.1 and TWIST 1.0.1 generate related modulation signals. TANGLE 1.0.0 is a four-oscillator polyphonic synth.

Internal modulation depth now scales to the travel available in each direction. TRACE delay uses only the available upward travel.

[Device page](https://volkerjunginger.github.io/OP-1/one-to-many.html) · [Download all four devices + manual](One-To-Many/One-To-Many-1.0.zip) · [Manual PDF](One-To-Many/One-To-Many-1.0-Manual-EN.pdf) · [Installation and credits](One-To-Many)

## FLUKE, HITS, FLUX and GRIP

**FLUKE 2.6.9** sequences melodies and six drum lanes with live loop recording, quantization and LOCK overdub. **HITS 1.5.3** pairs 17 synthesis models with six user sample slots. **FLUX 1.2.4** adds two independent LFOs per HITS pad, and **GRIP 1.1.2** shapes dynamics on synth, drum and master FX. The full set requires an original OP-1 with firmware 246 and Opus core 2.57 or newer.

With SYNC 2.5.3, FLUKE can follow Link Start/Stop and send its six drum lanes to Ableton Live over Link Audio. HITS sample pads offer four 8-bit Resample settings and a clean playback mode.

[Device page](https://volkerjunginger.github.io/OP-1/fluke.html) · [Download all four](docs/downloads/op1-devices.zip) · [English manual](docs/manuals/FLUKE-2.6.9-Manual-EN.pdf) · [HITS Sample Converter](https://volkerjunginger.github.io/OP-1/HITS-Sample-Converter.html) · [Changelog](Fluke/CHANGELOG.md) · [Installation](Fluke/README.md)

## HITSMD 0.1.16

33 drum synthesis models, 24 pads and six shared voices on the original OP-1. Requires OPUS Core 2.69. Separate installation; integrates with FLUKE, FLUX, GRIP and SYNC.

[Device page](https://volkerjunginger.github.io/OP-1/hitsmd.html) · [Download ZIP](docs/downloads/HITSMD-0.1.16.zip) · [English manual](docs/manuals/HITSMD-Manual-EN.pdf) · [Changelog](HitsMD/CHANGELOG.md) · [Installation](HitsMD/README.md)

## ESC Delay Trio 1.1.0

Three SoundHack delay ports by **ESC_CODE**, based on **Tom Erbe’s +bubbler, +delay and +pitchdelay**, built with the **Opus framework**.

| Device | Version | What it does |
|---|---|---|
| [Bubbler](Delay-Trio#bubbler-166) | 1.6.6 | Granular delay with density, timing variation, pitch and reverse grains |
| [Delayed](Delay-Trio#delayed-115) | 1.1.5 | Tempo-sync delay with resonant filter, Freeze and Smooth LFO |
| [Pitch Delay](Delay-Trio#pitch-delay-114) | 1.1.4 | Tempo-sync pitch-shifting delay with octave and loop-depth controls |

[Device page](https://volkerjunginger.github.io/OP-1/delay-trio.html) · [Release ZIP](docs/downloads/delay-trio.zip) · [Manual PDF](Delay-Trio/ESC-Delay-Trio-Manual-EN.pdf) · [Changelog](Delay-Trio/CHANGELOG.md) · [Installation, controls and source](Delay-Trio)

![Bubbler](Delay-Trio/Screenshots/Bubbler.png)
![Delayed](Delay-Trio/Screenshots/Delayed.png)
![Pitch Delay](Delay-Trio/Screenshots/Pitch-Delay.png)

Requires **original OP-1 firmware 246 and Opus core 2.31+**.
Credit to [Tom Erbe / SoundHack](https://www.soundhack.com/) for the original algorithms, [LizardMan245 and the Opus contributors](https://github.com/LizardMan245/opus) for the framework, and [SquareWave Studio](https://squarewave-studio.github.io/op1-design-kit/) for design guidance. [Full credits and licences](Delay-Trio/Credits.md).

## Midi-Reverb 1.0.1

A mono ROM-based reverb and effects device by **ESC_CODE**, for the original OP-1 with **Opus core 2.31+**.Feedback, Cutoff, Mix and Program; Orange press changes ROM. Includes Original and approximate Low CPU engines and an optional Output-Filter. Master audio passes through.

[**Download Midi-Reverb**](https://raw.githubusercontent.com/VolkerJunginger/OP-1/main/Midi-Reverb/midireverb.opmod) · [**Installation, ROM requirements, controls and source**](Midi-Reverb) · [**Complete package**](Midi-Reverb/Midi-Reverb-1.0.1.zip)

![Midi-Reverb, ROM bank I](Midi-Reverb/Screenshots/ROM-bank-I.png)

**ROM dumps are required and are not included.** Supply your own compatible dumps and rename them as described in the device README. Credit to [Opus](https://github.com/LizardMan245/opus), [Eric Brombaugh and Paul Schreiber's reverse-engineering work](https://github.com/emeb/MIDIVerb_RE), and [thement's emulator](https://github.com/thement/midiverb_emulator). This independent project is not affiliated with or endorsed by Alesis.

The native build and desktop tests passed.
## Other devices

## Pulse Sync 1.1.9

A background plugin by **ESC_CODE** that synchronizes the original OP-1 to an external pulse clock through its audio input. Supports **24/48/96 PPQ** and **1/4, 1/8, 1/16 or 1/32 note clocks**, converted to the OP-1’s 24 PPQ MIDI clock. Includes adjustable pulse detection, silent clock monitoring, optional AutoStart/Stop and USB/Pulse clock priority.

[**Download Pulse Sync**](https://raw.githubusercontent.com/VolkerJunginger/OP-1/main/Pulse-Sync/pulsesync.opmod) · [**Manual, settings and source**](Pulse-Sync) · [**Changelog**](Pulse-Sync/CHANGELOG.md) · [**Complete package**](Pulse-Sync/downloads/Pulse-Sync-1.1.9.zip)

Requires **original OP-1 firmware #246 and Opus core 2.58+**. Select L+R (default), L or R to mute the same channels used for clock. Build and host tests passed. Hardware verification is pending.
