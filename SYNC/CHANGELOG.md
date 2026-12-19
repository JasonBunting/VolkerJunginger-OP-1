# SYNC and FX RACK changelog

## SYNC 2.5.3 — 2026-12-19

- Reduce Link Audio send overhead: skip unused drum stems when streaming the sum, avoid unnecessary copies for contiguous packet buffers, and gate diagnostics by panel visibility.
- Improve sample-accurate timestamp accumulation and packet offsets; retain the existing wire format and 12-channel budget.
- Maintain subscriber masks on channel removal and socket close; validate plugin statistics lengths before parsing.
- Preserve pre/post drum sum, six individual outputs and existing clock/transport behavior.

FX RACK remains at 1.5 and its module is unchanged.

The 19 December 2026 release passed local Blackfin builds and host regression tests. Physical OP-1 acceptance of these exact patch builds is pending. The existing English manual is supplemented by the changelog.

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
