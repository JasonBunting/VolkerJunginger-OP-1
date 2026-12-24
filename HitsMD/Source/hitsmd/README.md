# HITSMD 1.0.0 — original OP-1 / OPUS

Version 1.0.0 is the public release version of 0.1.16. No DSP, controls, compatibility or state behavior has changed. Physical verification of this exact binary is pending.

The preceding 0.1.4 version was built and decoded for BF524 using the official OPUS 2.69 kit with GCC 13.3.0 (C/C++17). Version 0.1.5 was built and decoded locally; 0.1.6 improves the DSP and maps the HITS panel layout to HITSMD. The user confirmed stable six-voice drum-sum streaming on 0.1.13 with SYNC 2.5.2. Hardware verification of the Cut/state fix in the new version is pending. See the historical BUILD-REPORT.md.

- ID: `esc.hitsmd`, engine: `hitsmd`, author: ESC_CODE.
- Target: original OP-1, OPUS Core 2.69 / SDK pin
  281b8bd4c651c672ce72d4d7a1fbfd37998c7153.
- 33 independently implemented synthesis models based on the MIT MNMD source,
  24 keys, twelve native handles, six actual shared DSP slots.
- Native kit adapter, note callbacks, choke, pitch ratio, 64 samples at 44.1 kHz
  converted to 128 at 88.2 kHz using causal linear interpolation, six dB
  headroom. Pitch ratio bounded to 1/8–8x and verified only in host tests.
- No audio allocations or floating point. The fixed pool requests at most 4.5 KiB of permanent L1 memory at startup, with SDRAM fallback. Actual placement and CPU savings need hardware verification.
- User-owned HITS key conventions and mini keyboard geometry referenced from
  public source. FLUKE 2.5.2 connects HITSMD using the companion handshake. Orange push toggles the true Drum Hold when FLUKE is active; Shift + pad communicates edit selection. SYNC, FLUX and GRIP companion providers are integrated; the mini keyboard shows FLUKE lane activity and edit selection. Split/Cut delegates edited-lane deletion and jump to FLUKE.

## Performance changes

New in 0.1.2: exactly rounded Q31 multiply using the BF524 dual 40-bit
accumulators (seven instructions, inlined); portable split-product fallback.
Native packed words are cached per handle, with validation only on change.
Mute avoids gain multiplication while keeping the generator and choke
progress advancing. Explicit union member lifetime, native ABI type fix,
publication guards and T1 modal declarations improve correctness.
The 0.1.0–0.1.1 improvements below remain in place.


1. Original BF524 lacks the OP-XY 32x32 multiply instruction. Use bit-exact Q31
   from four 16x16 partial products instead. Host path uses a direct arithmetic
   right shift. Both yield the original samples exactly for tested vectors.
2. Constant-time handle lookup and explicit invalidation of stolen handles;
   capped at six states, no seventh hidden voice.
3. Cache normalized machine parameters, recompute only on a change; exact
   32-bit gain derivation removes a 64-bit division at trigger/update.
4. Split fade from the normal sample loop, exact full-scale fast path; default
   pitch skips ratio multiplication. Native choke owns group behavior.
5. Native 2x conversion uses integer interpolation and one Q31 conversion
   per source sample, not a second DSP render.
   
Host benchmark median 454064 us before, 300068 us after, ~33.9% lower time.
Same checksum 8c44ff51 over six voices per model, 1536 blocks/model, 33 models.
This is x86-64 on this test workspace (three alternating trials);
much of this saving is from the host arithmetic implementation and cannot be
extrapolated to the BF524. No physical BF524 timing or hardware speed comparison exists.

## Native T1 controls

- Four turns: primary machine controls. Shift + green always adjusts pad level; other shifted turns access secondary controls. A free slot is used when possible; on eight-control models one secondary control is hidden, preserving its stored value.
- Blue push: next model; green push: next choke group (0–15); white push: next SRR (0–15); orange push: FLUKE Hold. Model change initializes its eight raw values to 64; pad level/filter/SRR/choke preserved.
- Shift + white push: toggle pad control bank (level/filter/SRR/choke). Shift + green still adjusts level.
- Shift + keyboard note: silent focus selection; encoder edits retarget the
  focus even if a sequencer selects another pad. Ordinary keys exit edit.
- With FLUKE selected, hold Split (Cut) and press the edited note to remove its sequencer lane; without a lane in Edit, Split retains the FLUKE jump action. No drum sound record is deleted.
- OPUS additive LFO deliberately disabled for packed kit fields. FLUX uses the semantic, slot-scoped companion provider.

## Host tests

`make test` runs the 33-machine smoke test, split-product equivalence over
1,000,081 pairs, an additional accumulator-math equivalence test, and full sample regression hashes against 0.1.0 with 132
model/parameter/filter/SRR combinations. `make benchmark` runs the six-voice
workload. `OPUS_KIT=/path/to/Opus\ Plugin\ Kit make native-test` tests
mocked callbacks with the actual SDK headers. Use the 2.69 pin, not the
older SDK header in the public OP-1 repository.

## Local build

Use your existing OPUS 2.69 Plugin Kit and Blackfin GCC toolchain (both
`bfin-elf-gcc` and `bfin-elf-g++` targeting BF524; if it is C-only, a C/C++
frontend build is required, enabling `--enable-languages=c,c++`). Do not
overwrite a working C-only compiler. The script runs the official packer
and decoder before replacing a previous successful output. Set
`HITSMD_PORTABLE_MUL=1` for the split-product diagnostic build.

```bash
OPUS_KIT="/path/to/Opus Plugin Kit" \
OP1_BFIN_TOOLCHAIN="/path/to/bfin-toolchain" \
./opus/build_opmod.sh
```

Output if successful: `build/hitsmd.opmod`. The script stages C++ target assembly
for the kit, which ordinarily only accepts C and assembly. No alternate
fake binary or code-free manifest is generated. The target build and import/relocation checks now pass in the Linux workspace.

## Before installing on the OP-1

Only use a successfully packed and decoded file. Back up the instrument.
Check manifest core/ID/imports, device load/open, saved kits, all model
settings, six-voice worst case, choke/retrigger/stealing, pitch and edit with
sequencer playback. Verify physical audio headroom and voice initialization/
thread serialization. Measure worst cycles in OPUS developer mode; 580525
cycles/block, 10% aspirational = 58052 cycles (not verified). Check
coexistence with other devices before general use. No device test recorded.

## License and provenance

Original MNMD and open-xy MIT license files retained in vendor/. Original
upstream hashes in provenance.json; engine.cpp, trx_cb.hpp and q31.hpp are
now modified, not verbatim upstream. See PATCHES.md. SDK headers and packer
are not redistributed here; use the user's OPUS kit. See the historical
INTEGRATION-PLAN-0.1.0.md for the full future companion-provider integration.

## Local project build (macOS)

The canonical source is `development/devices/hitsmd`. The OPUS kit is
`work/opus-baseline-2026-12-01/plugin-kit` (Core 2.69). The existing GCC
13.3.0 C compiler/assembler/linker are shared; a separately installed
`sdk/toolchains/bfin-elf-gcc-13.3.0-cxx` frontend compiles only the
freestanding C++17 translation unit to assembly. No libstdc++ is required.
The usual project pipeline performs a fresh host preflight and repeated
Blackfin builds from a checked-in source tree:

```sh
python3 tools/op1/pipeline.py build --device esc.hitsmd --repeat --out outputs/devkit-cache/hitsmd-NEW
```

For direct development checks use `make test` and
`OPUS_KIT=/absolute/path/to/plugin-kit make native-test`.
A successful local build does not establish hardware compatibility.

## 0.1.3

Black RGB565 background, no parameter bars; real FLUKE Hold via orange push, only when FLUKE 2.5.1 Drum is active.

## 0.1.4 audit and optimization

- Fuse Q31 gain/fade and native 2x interpolation, keep static pitch/filter/SRR and unchanged normalized controls prepared. No change to saved kit words or six-voice limit.
- Correct TRX-CB voice-level overflow when ENH and TONE produce a doubled intermediate above Q31. Existing representable values retain the exact arithmetic; the formerly overflowing combinations now remain positive.
- Slot reservation prevents nested different-handle triggers from overwriting a slot being published; overlapping same-handle trigger is refused rather than orphaning a voice. Paired note ownership survives Shift, FN, duplicate routes and page exits. Failed pad selection does not publish a companion edit. Literal black fallback independent of theme.
- New deterministic 33-model randomized stress regression compares Q31 and native output for steal/retrigger/choke/kill, pitch endpoints and live controls, on all three arithmetic paths. Actual BF524 cycles, display and IRQ scheduling remain hardware checks.

## 0.1.5 – companion integration (source candidate)

Renamed to HITSMD with device ID `esc.hitsmd`, engine `hitsmd` and output `hitsmd.opmod`. The old HitMD IDs and presets are not automatically migrated. SYNC uses six pad-addressed pre-effect mono sends; FLUX uses per-machine length/timbre/color where available, level, pitch and the single bipolar pad filter; GRIP uses bass-drum model peaks. Hardware and target build remain to be verified.

## 0.1.6 – HITS panel and exact DSP optimization

- HITS-style amber pixel logo, black blank panel, original coloured labels, note display, choke/SRR line, mini keyboard with green lanes and red edit, Hold. Machine controls and pad bank stay unchanged.
- BF524 exact compile-time power-of-two / zero-low-word multiplications; TRX-B2 held-envelope stationary path and equivalent pre-gain clipping.
- Bounded stable L1 allocation for the voice pool with automatic audio-memory fallback, preserving cross-thread ownership.
- No sample-rate reduction, voice-count change, PCM or sound-record format change. Hardware CPU result open.

## 0.1.7 – centered panel

Approved minimalist TILT-colour layout: grey logo and labels, large centered white model, four encoder-coloured values and grey footer captions with coloured dots. Hold is always visible; its dot distinguishes a true FLUKE latch from off/unavailable. No icons, no background art and no change to DSP, presets, or control bindings.

## 0.1.8 — palette, control and DSP correction

- OPUS palette IDs throughout the page helper calls, not literal RGB; keyboard geometry tested against palette-only fill mock. Static lit logo/keyboard cached.
- Choke and SRR pushes now modify the packed pad fields directly. Shift + green edits level on every model; no storage format change.
- Target-only fast signal multiplications in TRX-CH/OH, TRX-B2, TRX-XT/XC; full precision phase, timing and envelope recurrence. Sine-table lease with immutable SDRAM fallback; exact native PCM gain path. 120 scenes compared to exact reference: worst 56.31 dB SNR, maximum peak error 14 PCM16 counts. Hardware CPU and subjective sound still require device verification.

## 0.1.9 — exact DSP rollback and audit

The 0.1.8 signal approximation, sine-table lease and new PCM gain path did not improve the reported hardware CPU load; all three have been removed. The complete machine/vendor DSP and numerical output path match the 0.1.7 source checkpoint, with only bounded voice ownership bookkeeping added. Existing exact 0.1.6 optimizations remain. Keyboard unselected white surfaces use the same grey palette as labels; active/edit colors unchanged.

- Atomic six-slot reservation and release, choke/kill and packed pad-word publication on BF524; no long interrupt-disabled DSP.
- Native page callback retains preset save ownership; encoder press/release pairing and slot revalidation harden edits.
- SYNC stem capture scoped to the current subscription slot, discarding old-slot blocks; GRIP ignores non-current-slot tails; FLUX rejects invalid target slots. Existing companion ABI unchanged.
- Frozen exact PCM hashes, malformed packed presets, six independent stems and routing transitions, all 33 model controls, and mock page cache restores are covered by the host tests. Hardware CPU and target IRQ behavior remain separate checks.

## 0.1.10 — FLUX machine targets and adapter performance

FLUX 1.2.2 discovers an optional versioned parameter provider. All named machine controls, including hidden encoder controls, can be modulated directly in T4; shared Level, Pitch and the bipolar Low/High Cut remain available. Choke and SRR are not LFO targets. Direct assignments refer to the machine's stored parameter slot: changing machines updates its name; an absent slot is inactive. Existing semantic targets and the original FLUX provider remain compatible. The vendor DSP, Q31 precision, voice count, sample rate, state-pool allocation and kit record format are unchanged. Static native patch words are read without redundant stores and unchanged live controls no longer copy the full core patch. Physical CPU and UI validation are pending.

## 0.1.11 — encoder acceleration

Continuous machine controls, pad Level (including Shift + green), and pad Filter use the existing HITS/TILT 120 ms encoder burst curve: 1× / 2× / 4× / 8×, limited to 64 increments per event. Choke and SRR retain their original unaccelerated increments, and unnamed slots are ignored. Burst state resets on timeout, reversal, or a different encoder, pad, model, sound slot or page bank; pad selection and encoder pushes reset it too. KeyHandler only, unchanged DSP, presets and FLUX/GRIP/SYNC interfaces.

## 0.1.12 — Relative FLUX modulation

All named machine controls, pad Level and the bipolar Filter scale the positive LFO excursion to the remaining upward range and the negative excursion to the remaining downward range from the stored pad value. Two LFOs addressing one physical control sum before scaling (Low Cut and High Cut have opposite directions on the shared filter). Pitch retains its one-octave excursion in each direction. Presets and unmodulated DSP are unchanged; existing nonzero FLUX modulation can sound different. FLUX 1.2.3 already provides the necessary normalized deltas.

## 0.1.13 — Streaming stability candidate

TRX-CH/OH reuse the already allocated Q31 output block as intermediate storage; the target compiler reports 256 fewer local stack bytes in the hat render routine. During full-scale envelope holds the exact multiply by Q31 unity is replaced with signed correction, with no change to samples, noise, filter topology, rates, envelopes, voice limits or presets. The optional diagnostic setting (off by default) shows pool placement (L1/RAM), peak allocated voices at block end, and peak core-render times per voice and per block in the HITSMD Mods panel. Timings are target cycle readings, not hardware results until measured. Toggle off/on to clear peaks. Use the existing OPUS monitor for global audio late/worst and thread stack. No changes to the main instrument page.

### 0.1.16 — audit (2026-12-21)

Deferred Choke and cancellation now survive voice publication; failed companion pad retarget no longer associates a previous patch with a new edit pad. No changes to machine DSP, model parameters, preset layout, or visual design.
