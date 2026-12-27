# Apple Silicon synthetic trace integrity

**PLAY-04 PARTIAL.** [Module entry](docs/research/title-compatibility-critical-path.md#play-04-module-entry)
now supports a pinned 28-byte TLS template, PCR stack links and zero
incoming LR on the bounded direct path. The SDK observation used an
authored module. Next capture module-specific worker reservations, APC
delivery and both image word preimages under one lifetime. Title execution
NO-GO. T550 HARDWARE PENDING.

**PLAY-03 PARTIAL.** [Entry stack replay](docs/research/title-compatibility-critical-path.md#play-03-entry-stack-replay)
matched the SDK allocator and ThreadState after dispatch worker setup. Six
stores fit. Next bind earlier subsystem allocations to the module and verify
pre-dispatch state across TLS, PCR and APC setup. Title authority remains
blocked for all eight stores. Original execution NO-GO. T550 HARDWARE PENDING.

**PLAY-02 PARTIAL.** [Entry authority](docs/research/title-compatibility-critical-path.md#play-02-entry-authority)
is mandatory for the synthetic static prefix. The immediate missing title
evidence is an independent entry-thread record tying incoming r1 to a live
stack mapping and its owner. No title execution. T550 HARDWARE PENDING.

**PLAY-01 HOST VERIFIED, TITLE BLOCKED.** [First execution path](docs/research/title-compatibility-critical-path.md#play-01-first-execution-path)
uses static lowering into the existing checked SDK context. The authored
19-step route ends at a store without a fictional root return. Next bind
entry context and both destination owners independently before admission.
Run the production SDK fence with the pinned include tree. T550 HARDWARE
PENDING. Original execution NO-GO.

**T611–T640 VERIFIED SUBSET.** [Bounded zlib frames](docs/research/title-compatibility-critical-path.md#t611t640-bounded-zlib-frames)
passed local replay on two compact archive records. Prefer FrameWindow
for sequential raw and compressed reads. Release each handle before
the next load. Other transforms and original textures remain UNKNOWN.
T550 HARDWARE PENDING. Original execution NO-GO.

**T581–T610 PARTIAL.** [Physical frame binding](docs/research/title-compatibility-critical-path.md#t581t610-physical-frame-binding)
verified seven short text frames on the local host across both DFPF
variants. Use only separately receipted entries. General payload layout,
compression and original texture interpretation remain UNKNOWN.
T550 HARDWARE PENDING. Original execution NO-GO.

**T551–T580 PARTIAL.** [Asset qualification](docs/research/title-compatibility-critical-path.md#t551t580-resource-metadata)
confirms DFPF record and name boundaries across two observed variants.
Payload mapping remains UNKNOWN. Synthetic 2D DDS/BC1 mip ranges pass
Debug, Release and ASan/UBSan on host. Check the compatibility ELF job
on the implementation commit for the target link. T550 HARDWARE PENDING.
Original execution NO-GO.

**T521–T550 PARTIAL.** Archive index and per-chunk delivery tested on host.
Diagnostics now go to stderr and structured stdout passes CI.
[Run 51082069532](https://github.com/Wilwous/brutal-legend-nx/actions/runs/51082069532)
at `605ee6a8980a4125e27faad39228b6940985526f` passed the AArch64
compatibility and SDK fence links and packaged the T550 ROMFS probe.
Use the verified inner `synthetic-t550/brutal-nx-t550.zip` (SHA-256
`aa62d550dc585dca39531e58edaa13c8a6aa6380cfdc569189e6dff2b3956414`).
**HARDWARE PENDING.** Capture the full screen and confirm normal PLUS exit
to hbmenu. SD remains untested. DFPF UNKNOWN. Original execution NO-GO.

**T491–T520 PARTIAL.** Explicit descriptor-backed verified ranges, bounded BIKi frame chunks; DFPF pairing unknown. See title compatibility critical path. Original execution NO-GO.

**T461–T490 PARTIAL.** Verified-source range streaming and sticky failure. See title compatibility critical path. Archive pairing and private SP lowering remain unqualified. Original execution NO-GO.

**T431–T460 PARTIAL.** Versioned SP store and bounded header reads. See title compatibility critical path. Original execution NO-GO.

**T401–T430 PARTIAL.** Exact Space byte gate. See the title compatibility critical path. Verify lowering and SP transitions before admission. Original execution NO-GO.

**T371–T400 PARTIAL.** [Exact scalar admission](docs/research/title-compatibility-critical-path.md#t371t400-exact-scalar-admission)
is opt-in. Synthetic host controls only. Check both ELFs on the current
revision. Next qualify instruction coverage and SP versions against the
private ledger. Original execution NO-GO. Earlier results below.

**T351–T370 PARTIAL.** [Bounded entry decision](docs/research/title-compatibility-critical-path.md#t351t370-bounded-entry-decision).
Host controls cover grant closure, stop sampling, indirect target and header
revocation. Baseline CI 50824899670 passed compatibility-elf.
Prior objective, bind ordered sites to exact addresses before effects and qualify private
observer order. Original execution NO-GO. Earlier milestones follow.

**T321–T350 PARTIAL.** [Isolated publication](docs/research/title-compatibility-critical-path.md#t321t350-isolated-publication) passes on the host
for a detached synthetic pair. No title authority. Revalidate private order
queries with explicit scope-local condition lists before citing them.
Prior objective, demonstrate complete observer confinement for the proposed entry,
including exceptional paths and context effects. Original execution NO-GO.

**T281–T300 PARTIAL.** [Dependency decision](docs/research/title-compatibility-critical-path.md#t281t300-dependency-decision)
covers the import and stream limits, two standalone ANSI subsets and the
detached BIKi index. Host tests and Switch ELF link passed at 3b7c30c.
Next, qualify an independent owner and observer record for the two words.
Original execution stays blocked. No new device package.

**T273–T276 CLOSED. T280 HARDWARE VERIFIED (synthetic only).** [Integrated synthetic probe](docs/research/native-image-horizon-integration.md#t280-integrated-probe)
built at 76bb7ae08. Host 9/9. User reported device PASS 78/78 and normal exit.
T277–T280 first title execution remains BLOCKED. [Title prefix](docs/research/title-compatibility-critical-path.md)
requires independent ownership and observer evidence. Original execution NO-GO.

**T241–T260 PARTIAL at 54ca5e8.** [Native binding](docs/research/native-image-code-binding.md)
now pins image generations and dispatch metadata and rechecks entry TLS.
Host matrices passed, including writable startup with 33 positive checks,
16 refusals and 11 zero-entry controls per profile. [Switch build](docs/research/native-image-horizon-integration.md)
was pending at that checkpoint. Keep historical packages. The [first boundary](docs/research/title-compatibility-critical-path.md)
requires independent ownership and first-observer evidence before any title
admission. Original execution remains NO-GO. No further Edge runs needed.

**T228 PASS.** All six desktop controls passed at f9ce486.
Synthetic startup verified at bb7d66f25690. ARM64 pass 34/34, mismatch 17/17, stack loss 34/33 rejected. Both spans checked at entry and through the terminal instruction boundary. No title authority inferred. Preserve T228 evidence. Use the private launcher only for synthetic controls. See the [startup matrix](docs/research/xenia-edge-mac-activation.md#bounded-startup-observation).

Branch `research/switch-horizon-feasibility`. Baseline T165 `7ad2549`.
T185 `9dbd691` → T205 `54262f6` → T225 `9c1fab4` → launcher fix
`3680f5f744127474817e6406fd28644bc8e3b77a`. **T225 CLOSED at a47b32a. T226 CLOSED at 35384cb. T227 PASS at 733f2c79f1b0.**

## Established evidence

* [T185](docs/research/mac-xbox-trace-acquisition.md) distinguishes desktop
  initialization, ELF loader failure and synthetic XEX startup stalls.
* [T205](docs/research/xenia-edge-scalar-controls.md) establishes guest
  checkpoints and scheduler exits on stock Linux Edge. Four saved logs pass
  the register checks. They do not contain the required A64 JIT stream.
* [T225](docs/research/xenia-edge-mac-activation.md) closed on 2026-12-13.
  Both synthetic A64 controls passed on the same clean, signed executable.
  Guest exits 0/1, six/two target accesses and both replays were verified
  offline. Do not rerun this baseline. The known oracle alone cannot establish
  independent producer-to-sink integrity. Never copy a launched app for relinking.

## Focused checks

Use Python 3.10+ and a clean, standalone has207/xenia-edge checkout at
`218284ca4e14aa8a12989ea67441d4a8216eaf5e` in EDGE_SOURCE. ReXGlue is
outside this experiment. Its separate baseline and patch sets live in
[SDK locks](tools/sdk/README.md).

```sh
python3 tests/trace-evidence/test_edge_startup.py
python3 tests/trace-evidence/test_store_operand.py
python3 tests/trace-evidence/test_edge_integrity.py
python3 tests/trace-evidence/test_trace.py
python3 tests/trace-evidence/test_edge_xex_probe.py
bash -n tests/trace-evidence/edge_mac_trace.sh
git -C "$EDGE_SOURCE" apply --check "$PWD/patches/xenia-edge/t205-a64-scalar32.patch"
python3 tools/check_public_tree.py
```

## T227 store operands

The following reproduction instructions require fresh authorization.
Use the verified T226 object directory and configured Ninja tree. Point
T227_EDGE at the T225-patched source. Run the interleaving test with this
variable set. Use [the store builder](tests/trace-evidence/edge_store_build.py)
to build a separate archive with the emitter observer, then relink into a
new private directory. Check all three fresh profiles, emitted words,
signature and hashes. See [the scope](docs/research/xenia-edge-mac-activation.md).
Stop on any missing receipt, failed code check or changed oracle.

## Verified synthetic pair

The T226 desktop logger preserved 34/34 and 17/17 records. Injection lost
only ordinal two (34/33). Both replays passed. Preserve all three profiles.
Do not rerun this baseline. The clean-source reference below describes
the launch contract for future explicitly authorized changes.

Use a logged-in Apple Silicon desktop terminal. Verify Xcode, macOS SDK,
Metal and metallib first. Provide the required submodules including recursive
wxWidgets, Slang 2026.8 and Metal Shader Converter 4.0-beta2 or access to their
pinned sources. The [launcher](tests/trace-evidence/edge_mac_trace.sh) pins
CMake 4.2.3, Meson 1.9.2, Ninja 1.13.0 and Unicorn 2.1.4 in a fresh venv.
Set EDGE_PYTHON as needed. RUN must be a new, persistent private directory
outside both trees. Never reuse a previous path.

```sh
set -eu
xcrun --sdk macosx metal --version
xcrun --sdk macosx --find metallib
codesign --verify --strict /usr/bin/true
bash tests/trace-evidence/edge_mac_trace.sh "$EDGE_SOURCE" "$RUN"
for case_name in pass mismatch; do
  python3 tests/trace-evidence/edge_xex_probe.py verify "$RUN/$case_name/xenia.log" "$case_name" --jit a64 --receipt "$RUN/$case_name/run.json"
done
for case_name in pass mismatch loss bounded overflow incomplete; do
  python3 tests/trace-evidence/edge_integrity.py "$RUN/$case_name" "$case_name"
done
```

Require matching input hashes, both oracle results, a signed arm64 executable
with recorded digest and both run.json stop values equal to
`main_guest_exit_logged`. Require guest exits 0 and 1 respectively, exact
ordered PCs including the mismatch target, matching thread and window, six
accesses versus two reads with no stores, and replay agreement. Preserve
driver, build, binary, oracle and verifier logs and all six profiles privately.
Require matching producer and sink sequences for pass and mismatch, plus
rejection of the specific accounted stack store loss in the fault control.
Keep each producer.txt alongside run.json and xenia.log.
A host termination code alone proves nothing about guest completion.

Stop on failed preflight, missing receipt, deadline, premature host exit,
event mismatch or incomplete capture. Record the first failure. Even a pass
qualifies only these bounded scalar controls. It cannot prove global lossless
logging or cross-thread order. Preserve the accepted T225 pair separately.

G4 BLOCKED, G5 UNKNOWN, G8 BLOCKED. N-G4 BLOCKED, N-G5 PARTIAL, N-G8 BLOCKED.
Original title execution remains NO-GO.
