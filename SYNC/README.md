# SYNC 2.5.3 and FX RACK 1.5

Connect the original OP-1 to Ableton Live over USB. SYNC provides MIDI,
Link and Pulse clock plus bidirectional Link Audio. FX RACK processes a
physical input, a Tape track or a Link Audio return through the OP-1’s
synth effects.

[Download both devices and manual (ZIP)](https://raw.githubusercontent.com/VolkerJunginger/OP-1/main/SYNC/SYNC-2.5.3-FXRACK-1.5.zip) ·
[English manual (PDF)](https://raw.githubusercontent.com/VolkerJunginger/OP-1/main/SYNC/SYNC-2.5-FXRACK-1.5-Manual-EN.pdf) ·
[Changelog](CHANGELOG.md) ·
[Device page](https://volkerjunginger.github.io/OP-1/sync.html)

| Device | Version | Requirements |
| --- | --- | --- |
| SYNC | 2.5.3 | Original OP-1, firmware 246, OPUS Core 2.69 or newer |
| FX RACK | 1.5 | Original OP-1, firmware 246, OPUS Core 2.69 or newer |

## Installation

In disk mode, remove older copies of SYNC and FX RACK from the mods folder.
Eject and restart. Reconnect in disk mode and copy both .opmod files to
the mods folder. Eject, restart and enable the devices in OPUS.

## Link Audio and FLUKE

- Enable **Link Audio** separately from the clock source in the OPUS Mods
  menu. SYNC can transmit up to 12 audio channels. Choose Synth or Drum
  before or after their effects, Tape, Master or live inputs as needed.
  Instrument sends follow the active Synth, Drum or FX RACK.
- **6 Outs** exposes **Drum 1–6** as individual mono channels in Live.
  With a compatible FLUKE selected in Drum mode, the lanes map to outputs
  1–6 with HITS or Drum Sampler. With another sequencer, SYNC learns the
  first six distinct pads played. Press **Shift + Drum** to clear that map.
- Enable **Follow Start / Stop** in SYNC and **Link Start/Stop** in a
  compatible FLUKE, such as FLUKE 2.5.3. Start Live to start Tape and FLUKE
  on the first eligible Link downbeat. Live Stop releases FLUKE’s Hold
  and active notes. Play and Stop on the OP-1 control the local player.
- Receive a selected Live stream in **Tape/Sampler**, **FX RACK**,
  **TRACE**, or **FX RACK and TRACE together**. Use **LINK SOURCE**
  to select the stream.

## FX RACK inputs, effects and recording

Select FX RACK as a Synth engine. Turn Blue on T1 to choose mic, line,
radio, USB, Link Audio or an individual Tape track. The three Tape
tracks other than the recording track are selectable. The Tape tap is
pre-fader. If you select the current source for recording, FX RACK
mutes it and displays **CHOOSE TAPE**.

T3 controls the native Synth FX. T2 opens the additional FX RACK
insert. Press Orange on T1 to record up to four minutes of the
processed mono output. The 16-bit, 44.1 kHz WAV files appear in
`mods/records` in disk mode. The same signal appears in Live as
**FXRACK Out** when the Link Audio send is active.

## Credits and source

Developed by Volker Junginger / ESC_CODE. Thanks to LizardMan and the
OPUS contributors. SYNC incorporates Pulse Sync, Ableton Link and lwIP.
See the [license](LICENSE) and [third-party notices](THIRD_PARTY_NOTICES.md).

[SYNC 2.5.3 source](SYNC-2.5.3-Source.zip) ·
[FX RACK 1.5 source](FXRACK-1.5-Source.zip)

## Release verification

The 19 December 2026 release passed local Blackfin builds and host regression tests. Physical OP-1 acceptance of these exact patch builds is pending. The existing English manual is supplemented by the changelog.
