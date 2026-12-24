# HitMD 0.1.2 — audit and Blackfin build

Date: 2026-12-19. Source: Library HitMD-0.1.1-OPUS-Source.zip,
SHA-256 d610ef8d83736ba6812f20c38a357d203675935e6efcbf46ee6c2b82564ccb19.
Original file unchanged. Version incremented for the revised test candidate.

## Toolchain and project references

- Original OP-1, BF524 (-mcpu=bf524-any), OPUS Core / SDK 2.69.
- SDK pin: LizardMan245/opus commit
  281b8bd4c651c672ce72d4d7a1fbfd37998c7153. The pre-existing 2.68 kit
  was updated to this pin with verified Git blob hashes. Official packer
  and decoder used. HITS, FLUX and GRIP project manifests and SDK AGENTS,
  API, controls, manifest and sharing rules consulted. The available OP1R
  porting skill informed core/adapter separation and regression testing.
- Original FLUKE Mac toolchain and personal OPUS project skill directory
  not mounted in active Linux workspace. Rather than modify or claim to
  reuse it, a separate bfin-elf toolchain was built from pre-existing GNU
  sources: binutils 2.38, GCC 13.3.0, C and C++ frontends and libgcc.
  GNU source signatures verified (keyring trust warning). System GMP,
  MPFR 4.2.2 and MPC 1.3.1 runtime libraries used; compatible MPFR/MPC
  release headers obtained from pinned stegos/gmp-mpfr-sys commit
  d05f8207d0e64f14c50d62e70de236c00ff54cbc and blob hashes verified.
- No changes to the existing FLUKE project or its toolchain; no GitHub write.
- No libstdc++, exceptions, RTTI, dynamic global constructors, or C++ ABI
  runtime required. C++ is compiled to Blackfin assembly and linked by the
  OPUS C/assembly build process. See opus/build_opmod.sh.

## Findings and changes

1. Target-only compile failure: the exact-width SDK pitch type is unsigned
   long on BF524, unsigned int on the host. Pass opxy::u32.
2. Hot Q31 multiplication: original split-product function compiled to more
   than 30 instructions including frame/branch operations; inline a seven-
   instruction exact MAC sequence. The two 40-bit accumulators preserve
   the complete cross product and floor rounding. The signed extraction
   saturates MIN*MIN. Host arithmetic model, one million edge/random
   comparisons, regression hash and target disassembly support correctness;
   actual instruction semantics/timing still require physical testing.
   Static object disassembly contains 1025 inlined MAC sequences (not a
   dynamic instruction or cycle count). Image grew from 106664 bytes in
   the ABI-only baseline to 114204 bytes. CPU saving not quantified.
   HITMD_PORTABLE_MUL=1 selects the earlier split product path.
3. Packed parameters: cache eight native words per note; only decode and
   validate when a word changes. Use one snapshot at note start. Only write
   changed words. Skip gain multiplication when zero, but continue DSP and
   choke state so an unmute does not restart the voice.
4. C++ union lifetime: explicit placement-new before resetting selected
   trivial member. Compile-time checks require trivial state and destructor.
5. Native publication: invalidate previous mappings before mutating, publish
   after initialization; pending flag briefly silences interrupting renders
   and prevents premature allocator retirement. This improves the likely
   single-core interrupt case, but does not prove general thread safety.
6. Control routing: modal, nofn, drum T1 declarations and own-engine guard;
   direct page_key fallback for notes. Existing edit/mini-keyboard geometry
   retained. No full firmware or provider coexistence verification.

## Results and limitations

See TEST-RESULTS.txt. No CPU percentage measured. All host/mocked tests
passed, official target packaging and decoding passed, no checked manifest
line. No physical load, audio, timing, memory placement, or FLUKE-family
coexistence test. Native drum engine is standalone: FLUKE/FLUX/GRIP/SYNC
companion provider integration remains out of scope of this build.
Do not label as a release until the hardware acceptance tests pass.

## Hardware acceptance

Back up OP-1; install in a controlled test setup with OPUS Core 2.69.
Test load, T1/minikeyboard, shift edit during sequencing, kit save/reload,
all 33 models and parameter extremes, notes over six voices, fast retrigger,
choke, pitch range and mute/unmute. Measure worst-case six-voice CPU in
developer mode (especially P-I and EFM models, with filter/SRR). Verify
audio level and interruptions when changing parameters. Verify other HITS/
FLUKE-family devices and ordinary stock drum controls are unaffected.
