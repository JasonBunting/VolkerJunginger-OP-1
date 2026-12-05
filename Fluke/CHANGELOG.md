# Changelog

## FLUKE 2.5.0 · HITS 1.5.0 · FLUX 1.2.0 · GRIP 1.1.0

### FLUKE 2.5.0

- Follow Ableton Link Start/Stop with SYNC. Use FLUKE’s six drum lanes as distinct Link Audio sends in SYNC’s 6 Outs mode with HITS or Drum Sampler.
- Preserve the transport phase when duplicate clock ticks arrive. Keep note release handling tied to the Melody or Drum callback that owns the note.

### HITS 1.5.0

- Mix synthesized drums and up to six numbered WAV slots across the 24 pads. Load user samples from `mods/hits/`.
- Shape sample tails with Length and share choke groups between synthesis and sample pads. Green press selects the choke group.
- Use Drive before resampling. Choose CLEAN or four 8-bit settings from HD at 12 kHz through HIGH at 6 kHz, MID at 3 kHz and LOW at 1.5 kHz.
- Ignore the reserved pad-data bit when reading the synth Decimate setting.

### FLUX 1.2.0

- Run two independent free-running LFOs per HITS pad. Push Green to switch between millisecond and tempo-synced rates.
- Restrict pad modulation to the active HITS drum engine and handle native page artwork setup failures.

### GRIP 1.1.0

- Keep the HITS kick detector on Drum FX. Synth and Master use the incoming audio signal for detection.
- White push toggles Kick SC on Drum FX with HITS selected. Orange push toggles FLUKE Hold on Drum and Master when the companion devices are active.

### Downloads

- Added the revised English manual and the standalone HITS Sample Converter to the suite ZIP. The converter also runs from the device page.

### Previous published versions

FLUKE 2.0.4, HITS 1.0.4, FLUX 1.0.5 and GRIP 1.0.4 introduced accelerated encoder adjustments. FLUX 1.0.5 added its missing-HITS message on the Synth page. GRIP 1.0.4 hid Kick SC and Hold on Synth FX.
