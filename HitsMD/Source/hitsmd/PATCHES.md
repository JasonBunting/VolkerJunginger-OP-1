Local changes from prototype 0.1.0:
- vendor/openxy/opxy/q31.hpp: original OP-1 split multiply, portable arithmetic shift,
  no BF70x wide-product asm.
- vendor/mnmd/engine.cpp: cached normalized controls, per-block pitch pointer
  in place of fixed middle-C table.
- vendor/mnmd/trx_cb.hpp: removed name of unused argument (warning-clean).
- src: direct handle map, cache, exact gain, fade/level branch, pitch, choke.
- opus: native adaptation, manifest, local build script.
Upstream license notices and source provenance are preserved.


0.1.2 audit and target build:
- BF524 target ABI: use opxy::u32 for the pitch pointer, rather than unsigned.
- Q31: exact dual-accumulator multiply in seven instructions on Blackfin,
  host arithmetic model and portable split-product diagnostic fallback.
- C++17: placement-new begins selected trivial union member lifetime.
- Core: publish a handle only after initialization; retire before overwrite;
  zero-gain fast path preserves generator state and fade progression.
- Native: cache raw pad words, decode only changes; one note snapshot;
  pending guard around init/retrigger; write only changed kit words.
- Manifest: T1 drum modal / nofn; direct page-key note routing fallback.
- Tests: split/MAC equivalence, complete audio regression, native callback and
  cache regression, sanitizer and package checks.
- Build: stage and decode before replacing prior successfully built output.

## Local Mac handoff (2026-12-19)

- Apple Clang 21 diagnoses GCC's legacy destructor trait as deprecated.
  Select Clang's equivalent `__is_trivially_destructible` only for Clang;
  the GCC/Blackfin source path remains unchanged. Frozen audio regression
  `be612876e3267053` passes across all three arithmetic paths.
- Build adapter accepts a new output path and a separate GCC C++ frontend
  (`HITSMD_BFIN_CXX` or sibling `-cxx` directory). The shared existing
  OPUS C compiler, assembler and official packer remain unchanged.
- Local project host suite runs original optimized and ASan/UBSan tests.
- Use a scalar optional compiler flag rather than an empty array under
  `set -u` for macOS's Bash 3.2. No DSP or target flags changed.

## 0.1.4

- Added native fused output sink and per-slot prepared pitch and FX; legacy Q31 sink retained for comparison.
- TRX-CB: move factor two to the small reference level if the intermediate would overflow; preserve old exact rounding otherwise.
- Native adapter: pair forwarded/intercepted keyboard ownership, duplicate Hold with modifier changes, failed companion selection, explicit RGB black fallback.
- Hold a bounded per-slot/per-handle reservation around publication; injected nested trigger test for a full pool. Same-handle overlap is refused.
- New deterministic stress regression, including positive TRX-CB gain at high ENH/low TONE.

## 0.1.6
- q31.hpp: compile-time exact shifts / four-instruction zero-low-word BF524 products.
- trx_b2.hpp: exact settled swell and clamp-before-gain optimization.
- Native adapter: fixed pool with bounded L1 preference; HITS-derived pixel logo, note/choke/SRR, colour palette and mini-keyboard.

## 0.1.9
- Restore complete 0.1.7 machine/vendor DSP, native PCM path and build flags; remove unused 0.1.8 approximation and sine lease.
- Atomic bounded voice and record publication, page push release ownership, slot-scoped stem/sidechain, malformed-record regression.
- Use OPUS_COLOR_DIM for unselected white keyboard surfaces.
