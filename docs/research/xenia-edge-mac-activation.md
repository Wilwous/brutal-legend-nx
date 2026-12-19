# Mac Xenia Edge trace activation, T206–T228

Synthetic startup verified at bb7d66f25690. ARM64 pass 34/34, mismatch 17/17, stack loss 34/33 rejected. Both spans checked at entry and through the terminal instruction boundary. No title authority inferred. Native PCR and TLS backing is revalidated. Original execution remains NO-GO.

## T228 PASS — one bounded synthetic thread

The launcher selects [a profile](../../tests/trace-evidence/edge_integrity.py)
before spawning a fresh process. T228_SPEC consists of four lower-case
eight-digit hex fields (entry, terminal, guest TID, limit) plus a separate
128-bit window nonce in T226_WINDOW. Both sides check nonzero aligned PCs
in ascending order, one nonzero thread and 1–48 records. The endpoints
are instruction triggers, not a PC range filter. The terminal instruction
is counted before its effects. No guest stop or register mutation is added.

The producer binds the configuration to BEGIN. Only the first completed
window can publish END. Reentry, thread change in the active TLS context
or overflow disables capture and publishes an error instead. A partial
file, wrong nonce, absent terminal or sink divergence rejects acceptance.
The negative controls require their specific failure and normal guest
semantics. Historical receipts without a spec use explicit --historical.

| Profile on thread 6 | Inclusive PCs | Required outcome |
|---|---|---|
| Legacy pass | 82010000–82010068 | 34/34 |
| Legacy mismatch | 82010000–820100A4 | 17/17 |
| Loss | pass | reject 34/33 at ordinal two |
| Bounded | 82010044–82010064 | 13/13, nine instructions and four data events |
| Overflow | bounded, limit 12 | reject event 13 with 12 matching prefix records |
| Incomplete | 82010044–820100A4 on pass | BEGIN only, reject missing terminal |

Host tests exercised the compiled producer with a substitute sink and
separate persisted mutations, including exact capacity, overflow, repeated
entry, wrong thread and partial receipts. Only the tracer TU was rebuilt.
The T227 store object was retained. The signed arm64 build at f9ce486
had SHA-256 41116417f40cdec24ea18493e480386c7b82d56158b2bd0266634081511cd7b3.
All six restricted launches exited with SIGABRT before guest logs. Matching
crash reports locate the abort in AppKit registration. The same signed executable then ran on the desktop with six fresh profiles.
Legacy counts were 34/34 and 17/17 with exits 0/1. The bounded window
matched 13/13. The checks rejected the missing stack store at 34/33,
overflow at event 13 with a 12-record prefix and an unreachable terminal.
Guest validators, replay, machine-code and artifact checks passed.

### Startup readiness

Edge can report the selected guest's ordered hooked PCs and opcodes,
scalar32 EA, read value or store operand, and selected register checkpoints.
The earliest such event is only the first observed in that window. TLS
does not establish cross-thread order, coverage before entry, or coverage
of unhooked MMIO, atomics, vector and HLE paths. Other accesses can be
invisible. Reject any startup inference requiring such missing coverage.

The smallest next observation would pair the two regions' pre-entry owner,
reservation, commitment, RW and initial bytes with the selected thread's
PCR/TLS and the first hooked access. The current hooks cannot supply that
snapshot or order provider initialization and early APC delivery against
other observers. Independent hardware or equivalent provenance is required
for original Xbox state and ordering. Those claims remain blocked.
No title execution or gate change follows.

## T227 PASS — ordinary RAM store operand

[The patch](../../patches/xenia-edge/t227-store-operand.patch) removes
ComputeTraceAddress, the extra LDR and its endian reversal in EmitStoreI32.
On the pinned ordinary plain and offset paths the STR consumes the source
or a materialized word in w17. The optional byte swap applies only to the
stored representation. The same HIR constant or still-live mapped source
is copied into w2 after STR, before the call. There is no load destination
to kill either address input. MoveGuestAddressToW uses modulo-32 addition,
with w0 for constant displacement, before PC packing in x1. The host base
or TLB address is never used as the guest EA.

The allocator maps integer operands to x22–x28. Address calculations can
destroy x0, x16 and x17. The adjacent mask fusion is vector-only here.
Neither scratch nor argument registers carry the operand across the store
or a native call. CallNativeSafe uses x0 and x9, the guest-to-host thunk
forwards x1 and x2 with context from x20, and the mapped registers are
callee-saved. Vector saves remain unchanged. The T226 producer receives
the same location and numeric guest word.

The [native control](../../tests/trace-evidence/test_store_operand.py)
extracts the old and new emitter bodies, substitutes a simple RAM mapping
and links their Xbyak words into arm64 leaf functions. A test-only observer
snapshots the written cell and replaces it immediately after STR. Across
24 combinations of byte order, aliasing, displacement, constants and wrapping
per version, the old observer read the rival word and the new one reported
the operand. All 48 executions checked the initial store, final cell,
packed PC/EA and live input registers. The new argument suffix allowed
only register operations. This test ends at the native call boundary.
The incremental build dumps STR and the argument words at emission time
without injecting guest instructions. The first restricted
launch ended during AppKit registration before guest startup. The signed
arm64 executable at 733f2c79f1b0b0dbee35c35668d274022175b328 had SHA-256
a0824a869971c6f585ef07ae909c7d0d7ad36ce1245e6dafc63daed30d61526c. The desktop run checked STR and register-only argument sequences
at entry and both positive target stores. Register checkpoints, ordered
PCs, guest exits 0/1, six/two target accesses and both replays passed.
The real logger matched 34/34 and 17/17 records and rejected the injected
34/33 loss at ordinal two. The competing writer was isolated to the
standalone native control. The desktop fixtures remain single-writer.

Only successful ordinary RAM stores in these controls are in scope.
No claims for MMIO, fault recovery, atomic/reservation operations, vectors
or other widths. The operand says nothing about another writer, global
order or the memory contents later.

## T226 CLOSED — independent producer record

The A64 emitter calls the trace helpers via the native thunk. The
[instrumentation](../../patches/xenia-edge/t226-producer.patch) records
TraceString PC/opcode and scalar32 direction, PC, guest EA and value
before IPRINT/DPRINT, filtering, formatting, the logger ring and file writer.
Each fresh process receives its own random window ID. The main thread
starts at 82010000 and includes the instruction at 82010068 or 820100A4.
The thread-local [capture](../../tests/trace-evidence/edge_integrity.h)
keeps the exact ordered records, so the index supplies the ordinal and
no digest is needed. It publishes a separate file by rename after close,
with thread, begin, end, count and fault flag. Overflow beyond 48 records
or a changed producer thread invalidates the window. An incomplete file,
missing marker or mismatched run ID fails acceptance.

The [comparison](../../tests/trace-evidence/edge_integrity.py) binds
the log markers and events to the main scheduler handle and guest ID,
then compares canonical records in order. The existing register, PC,
data, guest exit and replay checks still apply. The normal windows require
27 or 14 instructions, the stack store and six or two target accesses.
The extra pass control suppresses just the stack log call after accounting.
The guest store executes normally. Only rejection at ordinal two with
the rest exactly intact qualifies this control.

* Persisted mutations cover deletion, duplication, EA, value, order,
  thread, handle, opcode, nonce, truncation and invalid producer receipts.
* A compiled producer test gates delivery before stdout. Separately, a
  native arm64 harness called the changed Edge tracer object directly with
  synthetic inputs and a substitute log sink. It observed 34/34, 17/17 and
  the required rejection at 34/33. These tests bypass the JIT and queue.
* The signed arm64 desktop executable at 35384cb had SHA-256
  da7ada3702081695a590c3174284591170f3904a2c9b2429318ce970398e6bc0.
  Offline verification confirmed guest exits 0/1, six/two target
  accesses, two/zero target writes, both replays and 34/34 and 17/17
  records. The additional pass profile lost exactly the accounted stack
  store at ordinal two (34/33). The other records matched. All three
  receipts recorded main_guest_exit_logged followed by SIGTERM.
  All 46 artifact checksums and 12 manifest identities matched.

This checks delivery of hooked events within one window. It cannot prove
hook coverage, global ordering, integrity outside the window or protection
against coordinated edits to both copies. At T226, store readback measured the
post-store word. The fixtures have no competing writer, so delivery
verification does not require changing the emitter. A concurrent writer
could obscure the stored value. A separate experiment would need to compare
the original store operand against readback under controlled contention.

## T225 CLOSED — 2026-12-13

Fresh relink at a47b32ac3a774d0e5eb8fa40d9ca0cce90ac28c3, Edge
218284ca4e14aa8a12989ea67441d4a8216eaf5e, arm64 Release, ITRACE and DTRACE.
Both cases used the same executable, SHA-256
`8387cf50441eb89d78febba3f816b296fc62f0b38a1db508164d064fa9409d2a`.
The saved strict signature check passed. All 33 integrity entries, manifest
identities and both stop receipts were checked offline without guest execution.

| Synthetic control | Guest exit | Target reads / writes | Ordered PCs and register checkpoints | Replay |
|---|---:|---:|---|---|
| pass | 0 | 4 / 2 | PASS | PASS |
| mismatch | 1 | 2 / 0 | PASS | PASS |

Both fresh profiles reached main_guest_exit_logged. Each log independently
matched its main thread and scheduler exit. Host SIGTERM (-15) followed
capture. Target EAs and values matched the unchanged oracle including the
two previously corrupted loads. No independent logger loss check was
claimed at T225. The following earlier attempts document failure history.

## Environment and recovered evidence

The available executor was Linux x86-64. The Apple Silicon filesystem,
desktop session and private title checkpoint were unavailable. All work in
this cycle was recovery, launcher verification or trace-validator validation.
T205's Linux emulator logs preserve an earlier run and were reused as fixtures.

The T205 Git bundle, four log and run receipts, two synthetic XEX hashes and
Unicorn receipt matched their recorded checksums. The Xenia Edge patch
applies to source revision `218284ca4e14aa8a12989ea67441d4a8216eaf5e`.
The stock emulator previously ran the two controls to guest thread exit on
Linux. The positive guest reached the success marker with code 0 and the
negative guest reached the mismatch marker with code 1. The independently
executed Unicorn 2.1.4 payloads again matched six target accesses for the
positive case and two reads with no writes for the negative case. These
are synthetic results.

## Mac execution

The [launcher](../../tests/trace-evidence/edge_mac_trace.sh) checks Apple
Silicon and the active console GUI, verifies the pinned checkout and patch,
and tests the selected macOS SDK, Clang and executable Metal compiler.
The pinned Edge shader generator runs both `xcrun metal` and
`xcrun metallib`. [Apple documents the Metal Toolchain component](https://developer.apple.com/documentation/xcode/downloading-and-installing-additional-xcode-components).
If that preflight fails, select an existing compatible Xcode installation
with a per-command `DEVELOPER_DIR` or install the missing Xcode component.

Use a clean standalone Edge checkout with its own Git metadata. The launcher
copies the source and dependency caches, initializes the upstream macOS
submodule set in the copy, and leaves CMake outputs in a new private run
directory. An isolated Python environment supplies Meson 1.9.2, Ninja,
Mako, PyYAML, packaging and Unicorn. The pinned Mesa-to-DXIL build requires
Meson >=1.4 and Ninja. It uses Python for code generation.

In the recovered Brütal Legend NX worktree, use the actual path to the
retained Edge checkout and a fresh output directory:

```sh
bash tests/trace-evidence/edge_mac_trace.sh /path/to/edge /path/to/new-run
```

Choose Python 3.10+ with `EDGE_PYTHON` if needed. The launcher regenerates
the two controls, verifies their T205 hashes, runs their exact payloads in
Unicorn before building Edge, and records the source and tool versions.
The build enables `XENIA_ENABLE_ITRACE` and `XENIA_ENABLE_DTRACE`, equivalent
to `--enable-itrace` and `--enable-dtrace`. Its binary checks record arm64,
SHA-256, signature and dynamic dependencies. The two guest runs use fresh
profiles and wait for a complete main-thread exit line in the file log.
`run.json` distinguishes a guest exit marker, a host exit, and a deadline.
Each launch has a 30-second observation window plus child-process cleanup.
A focused host test exercised both the receipt path and early host exit,
including a partial exit line and an earlier unrelated thread exit.

On the Mac, use `binary.log`, `oracle.log`, `verifier.log` and each
control's `xenia.log` and `run.json`. These records were retained for the accepted pair.

## Closure attempt, 2026-12-13

**BLOCKED before compilation.** The active Apple Silicon desktop and pinned
checkout passed the launcher checks through Metal discovery. The instrumentation
patch applied in check-only mode. Xcode 27.2 (27B52) installed the matching
Metal component through Components. A local adapter selected its mounted
compiler (32023.922) and linker with macOS SDK 27.2. A new small compute
kernel produced AIR and a MetalLib file. This tests the toolchain only.

The pinned release URLs supplied Slang 2026.8 for macOS aarch64 and Metal
Shader Converter 4.0-beta2. Slang reported the requested version. Strict
codesign verification of the converter returned CSSMERR_TP_NOT_TRUSTED
for arm64. The same error occurred on the mounted Apple compiler and
the system true utility. This points to a trust evaluation problem in
the session. The converter's authenticity remains unverified.

Upstream verifies a fresh download but returns early for a cache hit.
The launcher now checks a cached converter before copying and checks the
build copy after acquisition. A focused regression covers rejection and
success with a simulated verifier. No changes were made to the oracle.
No application, guest exits, JIT records, replay results or process
receipts were produced by this attempt.

Next, in a normal desktop session with working system trust evaluation,
run the system control and verify the same converter before any build.

```sh
codesign --verify --strict /usr/bin/true
codesign --verify --strict -R='anchor apple and identifier "com.apple.libmetalirconverter"' "$EDGE_SOURCE/.metal-shader-converter/4.0-beta2/libmetalirconverter.dylib"
```

If only the library fails, stop and investigate the release and signature.
Do not re-sign it. If both succeed, follow the [handoff](../../HANDOFF.md)
with a fresh directory. Preserve the outer launcher log even on preflight
failure. The following coverage assessment concerns the original cycle.

## Desktop execution follow-up

The operator reported exit 0 for the system control and explicit Apple
converter requirement in ordinary macOS Terminal. The managed session result
is therefore context-specific. Its underlying cause remains unknown.

The launcher now requests clone copies on APFS to avoid duplicating the
prepared source blocks. Filesystems without clone support can require a full
copy. Only root build outputs and scratch directories are omitted. The build
and profiles still need separate free space.

A valid final log alone previously allowed a late exit after the watcher
deadline to pass validation. Both A64 checks now require the matching run.json
with main_guest_exit_logged and a reaped host (normal exit 0 or SIGTERM
after capture). Guest status remains independently checked in the log.
The negative control still requires guest exit 1. No paired execution result
has been established yet.

## First instrumented desktop pair at 57544a7

The pinned Release build completed with ARM64, ITRACE and DTRACE enabled.
The app passed strict deep signature verification. Executable SHA-256
`f99466af3c86d33b02d1b6731d42516258f6f51307fdc0648b9fb133aef42c69`.
Both fixture digests and Unicorn checks matched. The positive attempt
hit its 30-second deadline with no main guest exit. A modal empty-profile
prompt was observed during the pair. The mismatch attempt reached the
main guest exit and passed the status 1, register and ordered-PC checks.
Both hosts were reaped after SIGTERM. Neither control passed replay.

The two A64 load records reported the loaded word and the next loaded
word plus four as effective addresses. Both fell outside the target range.
The old hook recomputed the address after the load, when a dying address
operand could already have been overwritten by the destination. The new
patch saves the address in the reserved argument register before loading
and emits the event only after the load. A transient opt-in flag skips
only the empty-profile prompt for these runs. Default behavior is preserved.
The changes still require a new desktop pair. Do not reuse the previous
profiles or treat this failure as a game startup result.

## Incremental build at 3dfd6fd

Seven build steps completed, including the two patched translation units.
The new arm64 executable had SHA-256
`9cdf9e1dc5d0bf8cc45015f203fae07db4bd6e3ad2d186da29396ed72e1f1a09`.
Strict deep verification rejected Contents/MacOS/xenia.log before the
driver started either child. The copied log matched the earlier bundle byte
for byte and appeared in the new resource seal. The wrapper redirected
the error to binary.log. Neither fixture has a new run receipt or replay.
File integrity alone does not establish a successful launch.

For a matching configured Ninja tree, [edge_relink.py](../../tests/trace-evidence/edge_relink.py)
reuses the Release link inputs with a fresh destination. Stage only Info.plist
and the application icon, install the pinned framework, sign using the build
recipe and require strict deep verification before running the pair. Keep
the previous bundles and receipts unchanged.

The first mismatch trace recorded 32-bit loads at PCs 82010018 and 82010020
with addresses 11223344 and AABBCCE1 instead of 8202FFFC and 82030000.
The effective addresses were filtered out before replay. The validator now
checks probe PCs before range filtering, while allowing unrelated stack traffic.
The emitter maps guest GPRs to x22–x28. Its scalar load path now computes
a 32-bit guest address in w1 before the load, packs the PC into the upper
half of x1 and passes the endian-adjusted value in w2. The native thunk
uses x0 for the context and forwards those arguments. Store tracing at T225
used a post-store readback. The subsequent paired T225 relink confirmed the
addresses and guest exits for these controls.

## Measured coverage and unknowns

The validator checks instruction PCs inside the single guest's capture
window, including the negative branch target, and correlates the selected
32-bit memory operations against the known per-thread sequence.
It also requires the checkpoint values, expected exit status and scheduler
exit. This cycle added refusals for instructions moved outside the guest
window and for a missing negative branch target.

The T225 oracle detects missing or extra control events without an
independent producer record. The Mac A64 result is confined to the two
synthetic windows. The scalar emitter hooks are downstream of the successful
memory operation. Device MMIO and reservation operations can use separate
paths. Aliases, vector accesses, JIT transformation effects, HLE, loader
and device coverage are outside the verified controls. The T225 trace
read back after the store and cannot establish cross-thread ordering.

No private Brütal Legend image or XEX was loaded this cycle. There is no
observed original PPC instruction, startup failure, module/import progress
or guest exception result. The two startup write regions have no new
observations. Initial contents, owner, allocation and commitment, RW rights,
first accesses and PCs, thread identity, provider ordering, PCR/TLS and APC
evidence remain open. No private title run is authorized.

Historical gates remain G4 **BLOCKED**, G5 **UNKNOWN**, G8 **BLOCKED**.
Native gates remain N-G4 **BLOCKED**, N-G5 **PARTIAL**, N-G8 **BLOCKED**.
Original title execution in the Switch runtime remains **NO-GO**.

## Bounded startup observation

Apply the startup overlay after T226 on the T225 source and retain the T227
store object. Use the private launcher with EDGE_STARTUP_CONTROLS=1. The
side stream has a 64-row ceiling and must close on the verified window nonce,
thread, terminal PC and producer ordinal. Only the two synthetic words spanning
the DATA boundary are sampled. The first instruction callback precedes its
effects and follows thread attach and APC dispatch. It is not a loader snapshot.
Later samples check mapping metadata. The guest's own loads verify written data.

| Property | Native mechanism | Edge synthetic observation | Independent Xbox | Gap | Next action |
|---|---|---|---|---|---|
| Owner and bounds | ReXGlue image allocation, Horizon module lease | Fixed allocation and XexModule instance | Unknown | Title owner | Match both spans to a live independent allocation record |
| Commit and RW | Space backing and grant checks | Heap allocation and protection epochs | Unknown | Actual permission lifetime | Correlate changes through first access |
| Bytes and writer | WritableImage authority and bounded scope | Entry bytes and T228 scalar ordinals | Unknown | Earlier or concurrent writes | Obtain a quiescent pre-observer sample |
| Thread | GuestThread stack, PCR and TLS checked views | TLS setup, entry SP and r13 | Unknown | Authentic initial context | Bind PCR and TLS to independent entry thread evidence |
| Initialization | Synthetic admission only | Attach and APC brackets | Unknown | Provider and actual APC delivery | Identify provider completion and pending callbacks before entry |

A page-table lock does not stop guest writers. Reject missing rows, epoch
changes and conflicting observations. Treat unobserved concurrency as unknown.
Only an isolated single-writer fixture qualifies. No global order, complete
instruction coverage, authenticated TLS contents or original startup authority
follows. G4/G8 and N-G4/N-G8 remain blocked. G5 unknown, N-G5 partial.

For the loss control, acceptance requires rejection of the sink stream for the
single missing ordinal two plus a complete startup side stream. Report this
as EXPECTED_LOSS. Never reuse that stream as a positive trace.

### Independent acquisition minimum

For each disputed span obtain a legally available hardware or independent
loader record at the same build identity. Bind reservation ID and bounds,
commit generation, owner and module, effective RW and initial bytes to the
same entry thread, SP, PCR and TLS before the first observer. Record provider
completion and APC disposition against that boundary. Follow the generation
through the first reader and writer, including intervening protect or release.
Require quiescence or an independent ordering witness across writers. Reject
gaps, reused addresses and unsynchronized snapshots. Until such a source
exists, native admission must not derive a write grant from Edge observations.
