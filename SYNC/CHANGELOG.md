# SYNC and FX RACK changelog

## SYNC 2.5

- Added six separate drum streams in **6 Outs**, with direct FLUKE lane
  mapping for HITS and Drum Sampler and learned pad mapping for other
  sequencers. Added pre- and post-FX Drum and Synth sends.
- Added a 12-channel Link Audio transmit budget and automatic send
  switching with the active Synth, Drum or FX RACK.
- Added **Follow Start / Stop**. Live starts Tape and compatible FLUKE
  on the first eligible Link downbeat. Live Stop releases FLUKE Hold.
- Link Audio can feed Tape/Sampler and its input monitor. The built-in
  microphone can remain available to FX RACK or TRACE in parallel with
  the Tape/Sampler return.
- Consolidated the physical input choices and their Pulse channel
  reservations in one table. Requires OPUS Core 2.69 or newer.

## FX RACK 1.5

- Uses the OPUS 2.69 input callback for built-in microphone and FM radio
  capture. The microphone can be used while SYNC feeds Link Audio to
  Tape/Sampler. Radio stays muted when a Tape track is the rack source.
- Follows the OP-1 input monitor button. The processed output is
  available to Link Audio as **FXRACK Out**.
- A Stop press during WAV initialization is now handled correctly.
  The recorder writes mono 16-bit PCM at 44.1 kHz for up to four minutes.
- Updated the combined English manual and device download.

## Previous published builds

**SYNC 2.0.2** added microphone, line and FM radio sends plus
Tape/Sampler, FX RACK and TRACE receive routing.

**FX RACK 1.1.2** added individual pre-fader Tape input selection for
the three tracks available outside the recording track.
