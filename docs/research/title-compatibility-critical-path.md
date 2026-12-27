# Title compatibility and critical path, T146–T165

2026-11-06. Baseline `ec2d4616211e47896391df79d6e9363c605b61e2`.
Original execution remains **NO-GO**. The cycle fixes two native ownership
defects and validates a bounded BIKi metadata profile on the base resource
corpus. Both user-confirmed hardware baselines remain preserved.

## Evidence and priorities

The private import readiness ledger matches all 274 original import identities
against the pinned SDK export tables (261 functions and 13 variables). It
incorporates 33 earlier signature and behavior records and preserves unknown
fields explicitly. The retained bounded evidence distinguishes two selected
static import observations from simple import presence. Original title
invocations and admitted bindings remain zero.

There are nine implementation profiles for eight distinct export identities in
the selected Horizon fixtures. Fill ordinal 294 has two profiles. The four
legacy SDK bridges and five native adapters have separate scope and provenance.
Earlier host SDK probes are a separate body of evidence. An export table row,
an implementation tag, a synthetic bridge, and a title binding are four
different things. The [versioned matrix](compatibility-matrix.json) records
the profile IDs and exact limits.

Priorities were the retained module/header dependency, reproducible native
ownership defects, and a bounded reader for the identified BIKi format. The
dependency order was preservation and reproduction, implementation, independent
format checks and production synthetic replay, then cross build and publication.
The frozen startup order is reused from the existing evidence. [Startup footprint](title-startup-footprint.md) · [Writer and observer contract](title-writer-observer-contract.md).

## Two reproduced defects

**Field construction.** A native caller could directly construct a Field with
a valid retained Metadata reader, a valid offset, and an unrelated guest address.
The before-fix fixture returned the unrelated address while reading the expected
BE32 value from the real header. The constructor is now private to the checked
lookup. A compile-time regression rejects direct construction. Runtime coverage
checks address and value through provider teardown, moved borrow refusal, and
last-reader cleanup. Existing absence, duplicate selector, wrong generation,
sealed cell and revocation behavior remain covered.

**Incremental resource verification.** A trusted native caller with the exact
staging allocation identity could restore writable permission after the first
hash step, replace a previously verified byte, then restore read permission.
The before-fix fixture published the modified bytes after the hash completed.
The reproducer uses only original fixture bytes and native management authority.

The stream now freezes writes under its existing allocation lease from the end
of delivery until publication. Ordinary protect and commit refuse write access
during that interval. A competing pin cannot publish the freeze. Publication
checks live read permission and consumes the freeze under the Space mutex.
The existing read-only and explicit writable handoffs remain available. Read
revocation and irreversible seals remain authoritative. Failed cancellation
with a competing pin retains the job and its freeze. The tests cover the
original byte mutation, moved lease, revocation, seals, cancellation and balanced
cleanup. These are native ownership guarantees under the checked Space contract.

## BIKi metadata profile

The original reader accepts a standalone revision-i envelope whose declared
extent equals the actual source extent. It validates the 44-byte fixed header,
bounded audio descriptors, and frame index including the final extent word.
The index must start at the metadata boundary and describe increasing in-range
frames. Extents are checked before narrowing or allocation. The profile caps
frames at 16384 and tracks at 32. The reader makes at most two bounded metadata
reads and rejects short reads, unknown tags, malformed lengths, and unsupported
envelopes. Track flags and the auxiliary header word remain metadata.

FFmpeg supplies an independent demuxer reference for the little-endian header,
track layout, and frame offsets. The stricter extent and index requirements are
this project's profile policy. FFprobe 9.0.2 was also run with stream probing
disabled on the independently authored fixture. It agreed on dimensions, frame
rate, sample rates and channel counts. A separate Python oracle checks the
canonical parsed index and descriptor digest. No FFmpeg code is vendored or
linked. [Pinned FFmpeg demuxer](https://github.com/FFmpeg/FFmpeg/blob/8105ae2afe2c4182a4ad44b1b9c45a3146f0c0b1/libavformat/bink.c).

The private read-only check reconciled all 74 base BIKi files against their
retained extraction records and file sizes. It read 245100 bytes of header and
index metadata in the independent oracle. The sanitizer-built inspector
matched the complete canonical parsed metadata for **67 exact standalone
envelopes**. Seven physical extents exceed the declared envelope and were
refused. Their first declared indexes are structurally consistent in the
independent audit. The extra intervals remain unclassified and were not treated
as padding. No payload was read by the private audit or decoded. Old extraction
hashes are provenance references. The audit hashes the new metadata prefixes
without rehashing the full movie payloads.

This closes a structural resource proof for 67 files. Codec decoding,
playback, original consumer binding, transformed FSB-like banks and dfpf archive
payload semantics remain open. BIKi track flags supply metadata only. They do
not establish an Xbox PCM, XMA or voice callback contract.

## Before and after

| Area | Before | After | Title relevance and limits |
| --- | --- | --- | --- |
| Module/header | Checked lookup plus a public unchecked Field constructor | GENERIC VERIFIED checked construction and retained lifetime | Related dependency is TITLE STATICALLY OBSERVED. Original provider BLOCKED |
| Resource publication | Writable rights could be restored during incremental SHA verification | GENERIC VERIFIED lease-controlled write freeze and explicit transfer | Reusable resource integrity. Original archive runtime still BLOCKED |
| BIKi | Signature inventory | GENERIC VERIFIED strict header and index reader. 67 base envelopes validated | TITLE APPLICABILITY PARTIAL. Seven suffixes and codecs remain unresolved |
| SDK / ABI | Selected scalar, FPR and VMX fixtures and four legacy memory services | Same numerical behavior, versioned profiles and current regression evidence | No new Xbox hardware contract. Compare prefix/units UNKNOWN |
| Threads / TLS | Owned native stack, PCR, registered TLS and closure checks | Same bounds with passing current production and lifetime regressions | APC, startup values, KTHREAD and reservations BLOCKED or UNKNOWN |
| Graphics / audio | Xenos endian and explicit vertex/index subset, front PCM subset | Existing Scene3D and mixer regressions pass with the frozen stream path | Shaders, texture tiling and compressed audio remain unsupported |
| Title execution | G4/G5/G8 and native gates retained | Zero new title admissions | External proof still required |

## Verification

All host profiles ran with the existing bounded process-group watchdog.
Debug, Release and ASan/UBSan passed. The table separates new semantic
assertions, expected refusals, and bytes where the runners report them.

| Suite per profile | Assertions | Expected refusals | Byte evidence |
| --- | ---: | ---: | --- |
| BIKi original contract | 11 | 33 | 84 metadata bytes read, zero payload. Separate canonical digest oracle |
| Variables / header lifetime | 108 non-byte assertions | 86 | 16 individual byte checks |
| V2 resources | 194 successful non-refusal assertions | 50 | 79000 byte comparisons |
| NativeImagePlan | 75 | 49 | 16384 byte comparisons |
| Generated module startup | 27 | 12 | Nine pre-entry cases with zero new PPC entries |
| Existing generated SDK compatibility | 23 | 5 | 1040 byte comparisons |
| Existing T105 integration | 42 | 11 | 39240 original resource bytes delivered |

Production ReXGlue module startup uses five functions, 33 instructions,
33 hooks and 12 checked memory sites. It reports result31, two native header
queries and one controlled stop. The existing T105 generated consumer delivers
streamed assets through the corrected path with 340 ticks, result340 and
1353/1353 completed services. Its original host underflow counter remains1.
The five-call SDK compatibility workload returns `0x89abcdef`. Stage15 reports
423 passing assertions including 72 refusals in normal/controller/no-trace
modes and 759 passing assertions including 93 refusals in stress mode. Its
seven expected negative compilations remain checked. Existing TLS, format,
transaction, graphics, PCM and ABI edge fixtures also pass.

Final host tests report zero unexpected failures, sanitizer findings and
remaining allocations/leases in the owned cleanup cases. The seven private
envelope refusals are expected and recorded separately. The original two
defect witnesses and intermediate AArch64 compilation diagnostics are retained.

The pinned offline devkitA64/libnx build checks the metadata, module startup
and T105 ELF targets. The hardware scope stays with T85/T105. No new NRO
or device acceptance is justified for the CPU and ownership changes.

```sh
python3 tests/bink-metadata/run.py --workdir "$OUT/bink" --ffprobe "$FFPROBE"
python3 tests/variable-imports/run.py --workdir "$OUT/variables"
python3 tests/platform-v2/components.py --workdir "$OUT/v2-components"
python3 tests/module-startup/run.py --workdir "$OUT/module" --toolchain "$TC"
python3 tests/platform-v2/run.py --workdir "$OUT/v2" --toolchain "$TC"
python3 tests/bink-metadata/build.py --workdir "$OUT/a64" --toolchain "$TC" --module-output "$OUT/module" --v2-output "$OUT/v2"
```

Output directories must be fresh and external. The optional FFprobe check
receives only the original fixture. CI runs the portable parser and ownership
regressions. Private resource audits, SDK-assisted production and cross build
remain local receipts.

## Stage disposition and critical path

| Stages | Outcome |
| --- | --- |
| T146–T147 | Reconciled selected service inventory and reused the finite startup dependency order |
| T148–T153 | Selected ABI, SDK, synchronization and TLS reviewed with regression evidence. Broader Xbox semantics remain PARTIAL/BLOCKED |
| T154 | Checked native field construction fixed and verified. Original provider BLOCKED |
| T155–T158 | Existing graphics and PCM subsets verified. New GPU or voice translations require actual format and consumer evidence |
| T159–T160 | Bounded BIKi metadata profile complete. Title applicability PARTIAL |
| T161–T163 | Production module/stream replays, metadata oracle and affected three-profile tests complete |
| T164 | AArch64 ELF checkpoint and public-only publication audit |
| T165 | Critical path assessed. Original execution NO-GO |

1. Establish live owner, reservation, commitment, RW permission and lifetime
   for the two fixed image-backed store destinations. Establish their initial
   bytes and the first observer ordering across provider initialization and
   early APC delivery. This is the smallest open evidence task.
2. Qualify the actual entry thread, registers, owned stack, PCR and TLS and
   resolve the required image initialization ranges without guessing virtual
   tail contents. Prove the bounded accepted call and stopping sequence.
3. Resolve applicable exceptional transitions, unknown continuations, and
   provider initialization/lifetime before admitting the selected fragment.
   Only then review the complete evidence against strict NativeImagePlan.

The preserved 19-site normal prefix has no ordinary SDK imports. The later
module/header consumer and Compare semantics are separate obligations. Neither
the BIKi results nor the two generic fixes establish the missing original
startup observations. **EXTERNAL EVIDENCE REQUIRED** under the retained T65
acquisition decision. Historical **G4 BLOCKED, G5 UNKNOWN, G8 BLOCKED**.
Native **N-G4 BLOCKED, N-G5 PARTIAL, N-G8 BLOCKED**.
The cycle stops at T165. [External tracing decision](xbox-startup-tracing-feasibility.md).

## T241–T260 decision for the first native boundary

**NO-GO.** The contract below describes a review boundary only. No original
image, execution token or title binding is produced. Reuse the
[frozen walk](title-native-image-readiness.md#t3--bounded-static-readiness),
[stack analysis](title-stack-context.md) and
[writer ledger conclusions](title-writer-observer-contract.md).

| Obligation | Classification | Local/static evidence | Minimum outstanding evidence |
|---|---|---|---|
| Entry and edges | VERIFIED within normal walk | Use only the frozen metadata entry. Two ranges, 20 sites, 19 dynamic instructions, one direct helper and its matched return. No ordinary imports on this path. | Bind exact source and translated boundaries to an authorized plan. Refuse any additional target or site. |
| Stop and budget | PARTIAL | Static cutoff after store two, before the next unverified initializer. | Enforce exact sequence and a hard 19-instruction ceiling before effects. Deny missing/extra sites, escape, re-entry and continuation. Hook counts or cooperative polling alone cannot enforce this. |
| Stack and registers | UNKNOWN live | Six saves touch 40 bytes in two intervals within a 492-byte envelope. The gap supplies no allocation proof. | Prove actual entry thread and aligned r1, nonwrapping owned RW window, nonaliasing, r2, r13, saved r28–r31 and LR, helper link and return state. Bind any other observable GPR, FPR, CTR, CR, XER and status fields or prove irrelevance. |
| Two fixed words | BLOCKED | Two adjacent full BE32 stores, eight bytes total. Source and saved copies establish file state only. | Bind each span to its module and owner, reservation limits, committed generation, initial bytes, RW, alias set, lifetime through stop and controlled teardown. Account for the unresolved image tail and any permitted observer. |
| Final eight bytes alone | CONDITIONALLY PROVEN | Complete constant overwrites remove the initial values from this projection under normal completion, no early reads, intervening writers, aliases or faults. | Neither the current readable interface nor the evidence excludes earlier observers. No waiver of initial bytes or write authority. |
| PCR, TLS and provider effects | PARTIAL | Template metadata covers 28 bytes and 64 slots. Synthetic checks cover different fixtures. | Qualify the live PCR, TLS index, initialization and ownership, launch/trampoline, callbacks, early APC and module publication. Resolve effects of the 13 variable providers or prove each irrelevant across this window. |
| Faults and rollback | BLOCKED | Host refusal, lease unwinding and stop controls exist. | Prove no externally visible partial effects or supply applicable exception dispatch, unwind and continuation semantics. Discard isolated failed state, join workers, release grants, unpublish and verify zero retained objects. Never resume past the stop. |

For a future review compare ordered PCs, saved payloads and addresses, matched
return, both BE32 transitions and unchanged neighbours, final register deltas,
provider effects and the exact stop reason. Use an isolated result until all
postconditions pass. A fresh native allocation may have a different host address
if every guest-visible address, alias, permission, lifetime and observable effect
is preserved. The local witnesses do not establish this relation. A private
stack or a similarly named provider is insufficient.

### External evidence decision

No newly qualified independent source was identified in the retained acquisition
records or startup ledgers. The later synthetic Edge observations are not an
Xbox title trace. No device discovery or title run was performed. Historical
equivalence remains blocked without an independent source. For the native
boundary, an independently justified closed-world proof of every relevant
observer and writer could substitute for matching historical internals. That
proof is currently absent.

First request a provenance-bound allocation and access history for the two
words, from **before materialization** to the pre-initializer stop, from an
authorized independent Xbox capture or equivalent primary record. Apply the
[existing protocol](xbox-startup-tracing-feasibility.md) and
[trace envelope](startup-trace-envelope.md). Include loader writes, initial
bytes, protection changes, aliases, first observer, thread/context, provider
publication, callbacks and APC enqueue/delivery. Require complete per-source
accounting and order witnesses at cross-thread dependencies. Reject missing
intervals, ambiguous order or generation reuse. Keep all raw evidence private.
If this first dependency fails, do not advance to original execution.

### T277–T280 application to the frozen prefix

The integrated probe checks an owned synthetic image, immutable dispatch
table, direct and indirect calls, retained context, checked loads and stores,
stop and cleanup. It does not instantiate the frozen prefix. Its helper,
indirect site and import are fixture-specific. Neither an instruction counter
nor a post-hoc site count constitutes the required pre-effect fence.

For the 19-instruction path require the frozen entry, one matching helper
return, six authorized stack saves (40 touched bytes within 492), two BE32
stores and no ordinary import. Stop before the unverified initializer.
Existing allocation leases can preserve a selected native backing and
the context checks reject stale generations. Neither mechanism selects the
correct incoming register values, authenticates the two title mappings or
closes earlier observer and exception paths. Reuse the external evidence
decision above. No new independent source has been supplied and the
conditional final-byte theorem still cannot authorize entry.

## T281–T300 dependency decision

The T3 graph, T9 context and dependency manifests, T150 import records and
T121 inventory agree on the separation below. Of 274 distinct identities
179 kernel functions, 13 kernel variables and 82 XAM functions are imported.
Two later dependencies have retained static observations. No dynamic use is
inferred. The separate 34-instruction generation audit explicitly excludes
title PPC. Earlier compile-only hooks do not establish a live call graph.

| Rank | Boundary and retained evidence | Remaining obligation |
|---|---|---|
| P0 | Frozen path and its incoming environment, zero ordinary imports | Both words and exact stack spans require owner, reservation, commit generation, RW continuity and initial or provably unobserved values. Bind incoming context, first observers, fault exclusions, stop and rollback. |
| P1 | Next initializer blocks continuation. The observed module variable and RtlImageXexHeaderField form a conditional later consumer chain | Qualify provider publication, module and header lifetime, selector and caller return boundary. The existing inline-word lookup is a subset. Ordering relative to the next initializer remains unknown. |
| UNKNOWN | Other kernel and XAM imports including memory queries, synchronization, user services and strings | Identify a reachable caller, argument ownership and observed failure path before binding. Early APC and provider effects remain P0 exclusion obligations independently of ordinary calls. |
| UNKNOWN | NtOpenFile, NtReadFile and scatter I/O, 19 dfpf headers and 19 candidate payloads | Establish pairing, offset base, units, bounds, transforms and completion semantics. Counts alone give no archive index. |
| UNKNOWN | Vd device globals, display and swap imports | Related synthetic adapters cover explicit endian modes, float5 vertices, checked BE16 indices and explicit pitched four-byte texture rows. Require title fetch declarations, tiling, shader constants, binding and render state before conversion. |
| UNKNOWN | XAudio render submission, XMA context and input buffer operations, 157 FSB-named files | The finite six-plane BE float conversion supports silent non-front channels and interleaved stereo PCM16 only. Resolve bank transform, codec, channel order, buffer lifetime and callbacks. |
| UNKNOWN | XamInputGetCapabilities, GetState and SetState | Existing eight-slot sampler and reconnect epochs do not define Xbox user mapping, packet numbering, dead zones, vibration or error codes. |

No retained edge establishes menu or gameplay reachability. P2 and P3 remain
unassigned. Import presence alone cannot establish blocking priority.

### Independently testable subsets

Pinned SDK revision f5337cdc947ff6d4c4196737e2c807a48f2a1fc2,
src/kernel/xboxkrnl/xboxkrnl_rtl.cpp, and the previous SDK descriptor
fixture support the following [ANSI helpers](../../runtime/horizon/ansi.h).
These are standalone operations, with zero new registered title bindings.

* Ordinal 300 initializes BE16 length and capacity and a borrowed BE32 pointer,
  or clears all eight bytes for null. Retain the returned lease throughout use.
  Require a sealed, bounded, terminated source and an aligned writable destination.
* Ordinal 285 uses the smaller explicit nonzero byte count and case-sensitive
  strncmp, including embedded NUL termination. Only sign and equality are
  portable. Reject sentinel lengths, case folding and mutable backing. No
  claim about exact nonzero return bits or an Xbox locale.

The archived extent records show only one of the 67 accepted movie files fits
the 65536-byte Service limit. All 67 metadata prefixes fit individually
(maximum 24532 bytes). This is a size comparison only. The new
[index adapter](../../runtime/horizon/bink_stream.h) takes an exact detached
prefix allocation, trusted prefix digest and independently measured physical
file extent. It copies bounded metadata under lease and returns no payload
authority. The separate full-file path requires sealed backing throughout
and checks every opaque chunk against frame boundaries and current read
permission. A stream transfer alone does not seal a file. No large-file
reader or playback claim. Seven suffix cases still refuse. No new title
file reads, extraction, generation, registration or execution.

### T297–T300 external handoff

The final-byte projection above remains the only conditional simplification.
The first observer and fault exclusions are unresolved. No additional P0
condition can be dropped. G4/G8 and N-G4/N-G8 BLOCKED, G5 UNKNOWN,
N-G5 PARTIAL. Original execution NO-GO.

1. With authorized Xbox 360 development hardware, identify the matching
   build, kernel, launcher and approved trace facility. First demonstrate
   loss detection, ordering and non-mutating observation on an authored
   control. A retail screenshot or debugger memory pane is insufficient.
2. Seek an existing qualified independent capture or provider records
   covering creation through the pre-initializer stop. Require both mapping
   histories, original and changed bytes, protections, entry thread,
   SP/registers, PCR/TLS, provider/APC events and all possible first readers,
   writers and fault paths. Correlate by lifetime and execution identity.
3. Keep raw records private. Supply a redacted coverage and integrity
   summary for review. Reject missing intervals and ambiguous ordering.
   This request does not authorize an original executable run.

The authored [contract fixture](../../tests/bink-metadata/compatibility.cpp)
passed 15 checks and 22 expected refusals per Mac Debug, Release, ASan/UBSan
and Linux ARM64 run. [Cross-link job](https://github.com/Wilwous/brutal-legend-nx/actions/runs/50611421314)
at 3b7c30c produced an AArch64 ELF with no strong undefined symbols.
ELF SHA-256 `da297bb10d44a34b6aa32d8ee1b033a2ba460ad337958d5dbd59d5f615bb7b5d`.
No NRO or device run for these subsets.

## T321–T350 isolated publication

T301–T320 reported Mac Debug, Release and sanitizer results for sealed
whole-file identity and the streamed ANSI borrow. The compatibility fixture
reported 16 checks and 23 refusals. Resource Stream reported 250 checks,
including refusal assertions, and 52 refusals. No new import binding.
A seal can preserve already substituted bytes. Compare the digest of the
complete sealed allocation under its pin to the original trusted manifest.
A pin prevents retirement, not permission changes. The detached index still
confers no payload authority. Do not extrapolate T280 acceptance to this code.

### Evidence impact

A bare string could activate a one-character conditional edge by substring
membership. A valid list or tuple of unique declared condition names has
unchanged reachability. Malformed queries now refuse even for identity queries.
Names start with an ASCII letter or underscore, followed by letters, digits,
underscore, dot, colon or hyphen. The union of proven edges in each scope
must remain acyclic. The public transitivity, cross-scope and queued-callback
cases pass. Quarantine private conclusions relying on malformed assumptions
or unspecified query provenance pending scoped replay. The symbolic overwrite
and aligned-SP counterexamples use no order-query API. Historical first-reader
absence remains unproved.

### Scope of the alternative

| Obligation | Evidence and limit |
|---|---|
| Private authority | VERIFIED for the authored harness only. A single thread constructs a private Space and ModuleLife, obtains a synthetic writable Region and retains its live allocation. No callback, tracing sink or shared Space escapes. A raw Space reference would let another reader observe the first store. |
| Partial failure | VERIFIED in the host harness. Abort before either store, halfway through each, between stores, after both or immediately before publication destroys unpublished state. A separate permission denial interrupts the second store. The half stores simulate tears. No guest fault model is implied. |
| Publication | VERIFIED for an immutable detached pair only. Read back both values, retire the region and module, then release-publish with one compare/exchange. Acquire consumption sees the whole pair. Losing publication leaves the previous object intact. No rollback after success. No module, guest thread or executable entry is published. |
| Initial bytes | CONDITIONAL. Per-byte observation masks before, between and after stores allow 1 × 16 × 256 independent triples out of 256 cubed. The middle observation may see only overwritten bytes. One read of a still-live byte or an alias writer defeats the generalization. |
| Stack/image | PARTIAL. Derive intersections by equating individual byte addresses and independently solving half-open interval overlap. Every aligned word residue admits an aligned conflicting SP. Require widened no-wrap arithmetic, actual per-span owner checks and separate retained stack, image, PCR and TLS mappings in one Space. A stale view after recommit refuses. A lease alone cannot prevent revocation. |
| Context and exceptional transitions | UNKNOWN for title entry. Saved GPRs, LR and SP affect visible bytes. PCR/TLS, provider callbacks and early APC may affect surrounding execution. A visible exception after one write cannot be repaired by discarding a private copy. |
| Historical equivalence and title admission | BLOCKED. The isolated projection needs no historical bytes under its premises. Those premises have not been established for the title. No historical or native gate changes. |

The [host control](../../tests/image-write-authority/isolation.cpp) exercises
the existing ownership types. It does not execute the 19-instruction prefix.
The next useful evidence is an exhaustive capability and effect boundary for
the proposed native entry. Account for all aliases, stack saves, observers,
provider and exceptional paths through the pre-initializer fence. Demonstrate
that each externally visible effect can be deferred until successful validation,
or supply its independently justified input and ordering. One escaped readable
handle or callback before the second store suffices to reject isolation.

## T351–T370 bounded entry decision

**PARTIAL engineering, title entry BLOCKED.** The T9/T10 normal-route summary
bounds the guest projection. Private manifests and conditional order queries
were unavailable here. No complete mutation ledger or observer closure is claimed.

| Producer and effect | Consumer, lifetime and authority | Ordering and decision |
|---|---|---|
| Entry r1 and frame updates | Thread stack EAs, backchain and outgoing SP, through stop | VERIFIED dependency. Store precedes base update. Validate each widened interval, alignment, originally owned RW backing and separation from image/PCR/TLS throughout. Live state UNKNOWN. |
| Saved GPRs r28–r31 and root LR | Stack reader or fault observer until overwritten | PARTIAL. Six saves touch 40 bytes within 492, without rights over the gap. Bind actual payloads or prove all reads irrelevant. Root LR supplies bytes, not this helper target. |
| Register temporaries and helper link | Matched direct call and continuation within 19 sites | PARTIAL. Use only defined bits. Identity reads do not prove a live payload. Bind each mutation and its stop/fault visibility to the private ledger. |
| CTR, CR, XER, FPR, r2 and r13 | Thread, handlers and providers beyond normal projection | VERIFIED no direct normal dependency per T9. No license to seed arbitrary inputs. PCR/TLS identity, initialization, lifetime and exceptional uses UNKNOWN. |
| Two fixed BE32 stores | Image owner and any alias until replacement | PARTIAL. All eight normal memory sites are stores. No ordinary load or ordinary import on this path. Initial-byte independence requires exclusive completion before observation, no competing aliases or interim fault exposure. |
| Provider, APC, callback, diagnostic and SDK effects | Other threads, registries, trace sink and retained host references, possibly beyond stop | UNKNOWN. Launch, observation and exception hooks may precede a store or outlive it. Require scope-specific ordering evidence and a closed observer set. |
| Stop and faults | Host owner, dispatcher and exception handlers at any prefix | BLOCKED. Exclude the following initializer before execution. An exception after one visible save distinguishes abort from no execution. No silent rollback or C++ substitute for guest exception delivery. |

### Enforcement and residual counterexample

Minimum intended authority is a single admitted thread, private context,
retained stack, PCR/TLS, the two writable destinations and a frozen helper
edge. No extra grants, external callbacks or externally visible diagnostics.
This profile is a HYPOTHESIS for title entry. Space owners, raw host aliases,
TLS current scope, dispatch implementations, shared module state, observers
and handlers remain trusted. Leases retain lifetime, not immutable permissions.

Image binding now rejects prior extra loans, acquires explicit host supplements
with image loans, unwinds failed acquisition and closes late grants. Module
and writable fixtures explicitly declare metadata and output. A malformed
site no longer reaches the site observer. Return LR is checked around that
observer. Denied indirect dispatch preserves the prior target. Cooperative
stop is sampled at dispatch, around observation and on planned memory-site
consumption. This cannot revoke an operation after its last poll. Diagnostics
and accepted callbacks can themselves be observable. Header address export
now checks live read access, including for a missing field. Consumers must
still validate at use.

Confinement, stack isolation, pre-effect enforcement and stop are PARTIAL.
A valid four-byte site can select a different aligned word in the same RW
loan. Even an exact final event count cannot reject that write beforehand.
Require a trusted ordered site and effective-address contract derived from
the frozen ledger, including the helper return and forbidden successor.
Enforce it before callbacks and memory effects with stable authority. Reject
unknown exceptional paths. Publication is VERIFIED only for the earlier
detached pair. Full entry publication and historical equivalence remain BLOCKED.

Linux Debug, Release and ASan+UBSan exercised the real Horizon headers with
a test-only PPC type substitute for the fence harness. Variable imports used
no substitute (127 positive, 89 refusals, 16 byte comparisons, zero remaining
allocations and leases per profile). No SDK ABI, migrated generated fixture,
Switch run, private order or original execution result follows. The previous
compatibility ELF belongs to the preceding revision. Require fresh CI results
for both ELF targets. No NRO or admission change.

## T371–T400 exact scalar admission

**PARTIAL.** On the preceding revision an authored store at the admitted
site wrote the adjacent word in the same RW loan. The optional
`Binding::lend_exact` profile rejects that operation before writing.
Legacy scopes still provide range admission only. No title is admitted.

* The trusted host supplies an ordered list, independently captured views,
  entry SP and expected store payloads. Binding copies the list and joins
  each PC to exactly one site in the code-identity-checked map. The list
  itself is trusted input, not derived or authenticated by the generated code.
  No observer, imports, extra grants, arbitrary base, vector or indirect call.
* One root, increasing sequential PCs, at most one direct helper and its
  matched LR return, explicit root return. A zero-target branch marker denotes
  only a sequential checkpoint. Conditional and nonsequential branches and
  repeated sites are unsupported. A return here models an authored stop.
  It does not establish a safe exit at an arbitrary title instruction.
* Unsigned scalar BE32/BE64. Absolute image EA, validated r2 plus signed
  16-bit displacement in RW image, or invariant entry SP plus signed 16-bit
  displacement in the retained stack. Widen before checking. Reject native
  wrap and misalignment even if a PPC low-word EA would wrap. No updated-SP
  interpretation, alternate GPR, MMIO or reservation operation.
* Compare exact allocation, offset, length, mode and mapping epoch. Consume
  the same view under the existing Space lock with live permissions. A
  pinned mapping resists decommit. Neither the stop poll nor checks on other
  allocations are atomic with that lock. The context must remain exclusive.
  The caller cannot treat a returned read value as an independent oracle.
* Memory advances after completion, call at admitted dispatch and return
  after LR validation. Failure latches the scope. Earlier effects remain.
  Reject preflight fallback, including retries with the old API. This does
  not revoke other host references or make a sequence transactional.

| Obligation | Evidence and remaining limit |
|---|---|
| Exact EA and BE payload | VERIFIED for authored fixed and stack examples. Positive r2 and real title operands remain unverified. |
| Identity, control flow and pre-effect checks | PARTIAL. The ordered hooks refuse skips, replay and wrong targets. Instrumentation completeness UNKNOWN. Correct hooks can surround an unreported host write. Equal numeric EAs cannot identify the source register. |
| Six saves and two image writes | Static normal projection only. Bind each private PC, predecessor, access, SP version, saved GPR/LR payload, owner and fault edge. Neither 40 touched bytes nor the 492-byte envelope defines those operands. |
| Entry context, stack and PCR/TLS | PARTIAL synthetic ownership, UNKNOWN live values. Check actual stack updates, register mutations and lifetime before using any normal-path reduction. |
| Observer and exception boundary | BLOCKED. No complete first-reader, callback, diagnostic, fault or APC ordering. No assumption replay inferred from public data. |
| Stop, publication and historical equivalence | BLOCKED for title. One matched helper in 19 normal sites and zero ordinary imports do not qualify the excluded initializer or rule out external side effects. |

Next compare the private ordered effect ledger against independently reviewed
generated-site coverage, including all changes of SP and the last edge before
the excluded initializer. Do not generate or run title code. Missing mappings
remain UNKNOWN. No new resource or SDK contract is inferred from this result.

## T401–T430 exact execution authority

* VERIFIED in the authored host harness. A native function with a retained
  Space pointer could use scalar or view access between valid sites.
  The exact root now gates public byte I/O, batch stores and updates under
  that Space mutex through helper return and terminal validation. A denied
  attempt poisons completion even when caught. Previous effects remain.
* PARTIAL. Generated macros use Scope and a null guest base. Only private
  paths service admitted scalar views, PCR checks and image TLS validation.
  Legacy range admission is unchanged. The test pointer is host supplied.
  Its availability to actual generated code is UNKNOWN.
* UNKNOWN. Mutable PPCContext, direct native calls outside dispatch,
  diagnostics, other spaces, mapping management, SDK and asynchronous
  work remain trusted or excluded. No sandbox or raw host pointer isolation.
  Host activity after the window is outside the stop guarantee.
* BLOCKED. Fingerprints and macro counts do not prove complete lowering.
  Bind each private site and SP version to reviewed operations and inspect
  final ARM64 loads, stores, aliases, calls and inlining. Check the excluded
  successor independently. Entry values, exceptional observers, publication
  and historical equivalence remain unresolved. No title authority.

## T431–T460 stack updates and bounded header reads

The authored exact profile separates entry SP from expected current SP.
An explicit update-store step computes EA from the prior expected SP;
the runtime checks ownership, alignment, permissions, bounds and payload,
writes BE bytes through the retained view, then assigns r1 and advances.
Preflight simulates the sequence without writing guest data. Relative
stack contracts, wrapping, non-store updates and unreviewed lowering are
outside this profile. Entry-relative operands stay entry-relative.
A refusal preserves prior completed effects; it is not rollback.
SP is checked at hooks; arbitrary native register mutations remain outside
the proof. The private report identifies one transition but the exact
opcode and operands were unavailable in this environment.

The selected module/header lookup reads only a fixed prefix and optional
catalog, then the requested word through an epoch-preserving slice.
No new header selectors or game resource formats are admitted.

Linux authored controls passed; real SDK and compatibility ELF pending.
No generated title code, runtime title execution or gate change.

## T461–T490 verified snapshot ranges

A stream range now binds the offset and length to the exact physical extent
and previously verified whole-source SHA256 of the immutable Service snapshot.
The caller supplies a separate SHA256 for the range. Validation uses subtraction
before conversion to a cursor. Each job owns a distinct source handle; existing
budgeted delivery, write freeze, incremental output hashing, publication and
cancellation are reused. The guest allocation covers only the requested range.
The legacy whole-file path remains available. A failed transfer cannot resume
even if a competing lease temporarily prevents rollback; it may only be canceled.
A range with mismatched identity or bounds is refused without a guest allocation.

The authored tests exercise separate cursors, chunk boundaries, EOF, wrong
parent and extent, overflowing offset, missing source digest, wrong slice digest,
and failure with a competing lease. Linux GCC Debug, Release and ASan/UBSan
are host evidence; SDK and target ELF checks remain separate. The Service
still snapshots at most 64 KiB per file; this is not large-file filesystem
streaming, a DFPF parser, or evidence of any title header/payload pairing.
No unknown field, endian convention or archive offset base is inferred.

The previous authored SP update stores use pre-update SP for effective address,
publish BE bytes before r1, and use the new expected SP at subsequent hooks.
The private opcode, stored operand and normalization against the original
structural ledger are not established in this environment. No entry authority,
no original execution and no gate change. Next qualify metadata/payload pairing
and offset units against retained evidence before adding a format-specific reader.

## T491–T520 opt-in native file ranges

Service retains one read-only descriptor per admitted file-backed manifest,
rather than increasing the 64 KiB snapshot ceiling. Under its existing lock
each source handle has an independent 64-bit cursor. Seek/extent checks
refuse unrepresentable offsets, short reads and changed sizes before guest
publication. The fixed 4096-byte input buffer is not a full-file cache.
A file-backed SourceRange explicitly leaves the parent SHA absent: a trusted
caller supplies the expected range SHA, and existing Stream staging verifies
it before take. No whole-file identity, mutable-source atomic snapshot or
unauthenticated guest file delivery is provided. Larger entries require trusted
digest receipts per at-most-64-KiB guest chunk; empty entries refuse.
Native file handles close at Service shutdown, not individual job cancellation.

Existing BIKi prefix inspection and checked frame-chunk selection use the same
verified range pipeline, with caller-verified metadata and independent chunk
digest. No codec or playback. DFPF fields, pairing, transformations and
archive-wide identity remain UNKNOWN. Host synthetic coverage includes an
ordinary 128 KiB fixture and a sparse file above 4 GiB, interleaved cursors,
path replacement, cancellation, changed length and wrong digest. Target
ROMFS file I/O and 64-bit seek support remain unverified at runtime.
No original execution or admission gate change.

## T521–T550 trusted archive descriptor boundary

The platform-v2 failure at baseline 8725728 was a JSONDecodeError from
components.py loading the resource suite stdout: a new file-backend diagnostic
line preceded the JSON object. Preserve strict JSON parsing; diagnostics now
go to stderr. No assertion or sanitizer is removed.

ArchiveIndex holds an immutable caller-trusted source/entry/chunk descriptor
set bound to one Stream. IDs and paths are unique, ranges are checked in
64-bit arithmetic, entries in the same source cannot overlap, and chunks must
provide exact consecutive coverage with nonzero trusted SHA-256 values.
The Service checks the admitted handle and source extent. At most 16 source
descriptors, 128 entries and 1024 chunks are accepted; each chunk is at most
64 KiB, with 4096-byte Stream step budget. Begin-at selects the entire
authenticated chunk enclosing a requested subrange and returns a slice.
The caller must consume and release each chunk before continuing. Publication
is per chunk, NOT atomic for an entire multi-chunk entry. A subsequent
failure does not revoke earlier published allocations. No DFPF parsing,
whole-file identity, codec processing or title evidence is inferred.

The separate T550 synthetic-filesystem workflow is triggered with the
[switch-file-probe] commit marker; it packages independently authored ROMFS
fixtures and tests file reads, independent cursors, verification, rejection,
cancellation and opaque BIKi prefix/frame bytes. SD is NOT TESTED: Service
continues to permit only the packaged ROMFS root on target. Target compilation and
linking passed in CI run 51082069532 at 605ee6a. The AArch64 PIE had no
unresolved strong symbols. Hardware verification still requires a full
screen photograph and normal PLUS exit. No prior probe is rebuilt by the new marker.

## T551–T580 resource metadata

Read-only observations across 19 base headers (58,488 records) reproduced
on two separate package headers (5,414 records). Both observed variants
share these big-endian 32-bit relations, with offsets measured in bytes
from the header file start. Field names below describe observations only.

* Word at 60 plus 16 times the count at 32 equals the string base at 20.
  The fourth word of every record shifted right 11 selects a nonempty
  NUL-terminated string start relative to that base. References can repeat.
* String base plus size at 28 rounded up to four equals the offset at 68.
  Adding twice the record count reaches the offset at 76. Adding 16 times
  the count at 80 then reaches exact header EOF. These are structural checks,
  with no interpretation of the trailing tables.
* Same-stem candidate payloads are multiples of 2048 bytes. The word at
  52 is within 65535 bytes of their end, but rounding it to 64 KiB fails
  on two base files and both additional packages. Treating record word
  three as a raw byte offset falls outside the corresponding base candidate
  50,823 times. Shifting it right three leaves 43 descending boundaries
  including the final extent check. A candidate length from the low 23 bits
  of word two shifted right one, followed by 2048-byte alignment, predicts
  48,178 of 58,488 base boundaries and only 10 of 5,414 additional ones.
  Neither a universal unit nor individual physical lengths are established.
* Four-byte samples at up to 64 candidate starts per file yielded no DDS
  signature. Two short compression-like markers among 1,145 samples do
  not establish a codec. Sampling cannot exclude embedded textures.

DFPF payload pairing, compression, title texture and geometry formats remain
UNKNOWN. No observed field creates a trusted ArchiveIndex entry.

The synthetic [DDS view](../../runtime/horizon/dds_texture.h) accepts only
canonical little-endian legacy 2D DXT1 headers, dimensions 1–8192, tightly
packed 4x4 blocks of eight bytes and exact total extent. It checks pitch-derived
top size and mip count, rejecting DX10, arrays, volumes, cube maps and padding.
The synchronous prefix authenticates each covering chunk before copying
the requested header bytes. A mip read verifies one complete chunk at a time.
Consume only the returned slice and release the allocation before resuming.
Header success gives no guarantee for unread chunks. No decoding, GPU upload
or title admission. The compatibility ELF includes a link-only DDS path.

## T581–T610 physical frame binding

A bounded local screen inspected at most 512 initial records and 32
candidate bodies per archive across six archives. For the selected subset,
the third big-endian word shifted right three gives a byte offset from
payload start. Its low three bits equal one. The second word equals twice
the stored length and the first equals 512 times that length. Alignment is
2048 or four bytes by observed variant. Adjacent boundaries were a screen,
not evidence of an exact stored length.

A reverse scan enumerated length-prefixed frames independently of record
offsets in the first 512 KiB of each of three payloads. Seven entries across
both variants matched a single frame each by name, physical interval and
digest. Two contain the full delimited reference and five contain the name
as a reference prefix followed by an underscore. The latter is weaker
identity evidence. The internal big-endian body count excludes its own
four bytes and includes the final NUL. All seven passed host replay through
the [frame reader](../../runtime/horizon/dfpf_frame.h), totaling 8439 frame
bytes. Digests pin the observations for replay, without proving provenance.
No general compression or logical-size rule follows.

The trusted receipt binds a manifest stem, both physical extents, the
88-byte header prefix and selected record digests, ordinal, name, interval
and payload digest. Four verified metadata reads use a separate 16 KiB
scratch arena on the same Service. Only zero auxiliary selectors are
admitted. The reader accepts a single frame up to 4096 bytes, checks
framing and name after chunk verification and transfers a read-only handle.
Release it after use. This verifies selected ranges only. The caller must
budget one page per attempted payload in the monotonic guest arena.
Public tests use authored files only. The ELF probe is link-only.

A candidate transformed-frame size relation matched just three of 25
sampled records. No independently verified texture dimensions, mip layout,
stored-to-logical conversion or codec. Title textures remain UNKNOWN.
T550 hardware pending. Original execution NO-GO.

## T611–T640 bounded zlib frames

Two compact records from separate archives have matching physical and
logical boundaries. The selected record's second word divided by two
gives stored bytes. The first divided by 512 gives output bytes. The
next aligned start bounds the input independently. A structural walk
of the final dynamic DEFLATE block checked code trees, backward distances,
end position and output count without expanding the data. A bounded zlib
reference then confirmed exact consumption, output length, stream end
and Adler-32. The C++ replay matched both reference output digests.
Stored to logical sizes were 410 to 4215 and 387 to 4384 bytes. Both
outputs contain a big-endian body count excluding itself, a text frame
and a terminal NUL. Neither repeats its full manifest name. These are
record-to-byte bindings, with no independent claim about game semantics.

The [decoder](../../runtime/horizon/dfpf_inflate.h) accepts only the observed
RFC 1950 wrapper and one final RFC 1951 dynamic block with complete trees.
The [frame window](../../runtime/horizon/dfpf_frame.h) requires compact
metadata, a zero auxiliary selector, independently pinned header, record,
stored and decoded digests, at most 4096 stored and 16384 logical bytes.
It verifies the complete stored chunk in scratch space, decodes privately,
checks output identity and framing, then publishes a sealed handle.
Cancellation is cooperative at operation boundaries and between symbols.
No general zlib support, codec inference from magic, or texture qualification.

One serialized window admits one live result. Reads return copies. Release
destroys that Space, and the next owner rejects old handles even when the
address repeats. Callers using the earlier direct Stream API still need
to budget monotonic pages. The host regression alternates test phases of
256 compressed and 256 raw loads with zero outstanding allocations and
leases after each release. ASan and UBSan ran with leak detection disabled.
A separate synthetic comparison against zlib matched 64 streams and two
equivalent mutations and rejected 1022 invalid mutations. Stored identity
is still required. Hardware pending. Original execution NO-GO.

## PLAY-01 first execution path

Choose ahead-of-time PPC lowering to native C++ with checked Space and
the production SDK context. This keeps executable code in the ARM64 binary.
Dynamic translation would require a qualified executable code cache, JIT
permissions and invalidation on Horizon. A hybrid interpreter could later
cover a measured gap but would add a second exception and state boundary.
Neither solves missing entry authority. Keep Edge as a separate comparison
tool and reuse the pinned ReXGlue context and existing runtime adapters.
See [reuse limits](../../THIRD_PARTY_NOTICES.md) and [Horizon constraints](switch-horizon-feasibility.md).
Retain notices for BSD SDK and MIT SIMDe components. The desktop runtime,
game code, SDK sources and private generated output are outside this change.
Heap availability, guest aliases, GPU coherence and JIT support remain
unproven on device. Do not assume a contiguous guest address mirror.

The [static prefix](../../runtime/horizon/ppc_prefix.h) has a hard ceiling
of 19 steps, one relative linked call and one matched helper return. It
compiles only the selected mflr, mr, addi/li, addis/lis, nop, bl, blr,
std, stw and stwu forms. Every mapped BE word, site owner, width, call
target, SP update and route position is checked before dispatch. The
existing exact view and payload checks still apply before each store.
The compiled root ends on the last fixed STW. Its LR retains the helper
link. Legacy exact routes still require the root return. No arbitrary
native callback can be selected by the prefix binder. This assumes trusted
compiled functions and an exclusive context. A late refusal can leave
earlier writes in the isolated image, which must be discarded.

The [SDK fence](../../tests/native-image-binding/fence.cpp) uses an authored
two-range program, high guest addresses, six stack writes and two fixed
writes. Eleven trials include stale plan shapes, wrong source bytes, stop,
payload and ordering failures. Separately, two verified compressed resource
body lengths passed through the authored register input and produced the
expected framed sizes. The title consumer is unknown. A data-only comparison
of the retained 19 instruction hashes, forms and successors found no missing
opcode class on that normal slice. No original word was lowered or executed.
This does not prove title register values, memory effects or exceptions.

First entry still requires the source/owner binding, live stack and register
provenance, PCR/TLS and variable-provider state, exact write authority for
both words and observer/exception closure described above. No normal import
call occurs in this slice. Later VMX, reservation/atomic and unwind needs
remain unqualified. The next initializer, module lookup and header consumer
must establish actual ordering before choosing thread, virtual memory,
file/completion, XAM and display services. The inventory of 261 functions
and 13 variables is not a missing-call count. First-frame evidence needs
a title command stream, Vd initialization and swap, shader translation,
fetch layouts, texture tiling, render state and render-target resolve.
A synthetic display or resource read cannot establish this.

For T550 use the existing verified ZIP. Merge its switch directory onto
the card manually, launch Brutal NX T550 File Probe in hbmenu and capture
the full revision and result screen. Expect four verified chunks, three
refusals, no live handles, allocations or leases and PASS=1 FAIL=0.
Confirm PLUS exits normally. ROMFS only. Hardware pending.

## PLAY-02 entry authority

The preserved normal graph, operand ledger and stack footprint agree on
19 sites and eight ordered writes. They share static sources. Neither
their agreement nor the earlier Edge synthetic observations establish
a live title launch. See [stack provenance](title-stack-context.md)
and [observer limits](title-writer-observer-contract.md).

| Entry field | Evidence and scope | Title decision |
|---|---|---|
| PC | Image entry metadata and static successors | Entry address established, live transfer unknown |
| LR | Incoming value saved before replacement, direct call determines helper link | Incoming LR unknown, helper link derived |
| r1 | Six relative stores, 40 bytes in two spans within a 492-byte envelope | No live aligned SP, reservation, nonalias or lifetime proof |
| GPR | Incoming r28–r31 supply saved values. The observed r8 identity reads do not supply a memory effect. | Actual values unknown. No substitution from the SDK fixture |
| CR, XER, CTR, FPR | No required incoming value for the selected normal effects | Exception and later handoff state unknown |
| TLS, PCR, r2, r13 | Template and slot metadata plus synthetic thread mechanics | Original provider, initialization and live ownership unknown |
| Image writes | Two constant BE32 destinations, values and normal order derived | Initial bytes, generation, permitted observers and RW owner unproven |

The helper saves precede the backchain update. The update stores the old
SP before r1 changes. The fixed pair follows, then the cutoff. The relative
stack spans cannot be placed against absolute image mappings without an
independent SP. The nearest missing evidence is a single entry-thread record
binding r1 to the owning live stack interval, permissions and generation.

The [prefix binder](../../runtime/horizon/native_image_binding.h) now requires
a trusted context and eight ordered grants alongside the exact steps.
It checks thread, module instance, plan lifetime, allocation identity,
stack bounds, disjoint writes, preimages, backchain and terminal image
ownership outside static TLS. The root rechecks GPR, LR, CR, XER, TLS
bytes and all eight preimages inside the Space window before dispatch.
Each site compares PC, SP and LR before its effect. The original exact
view, payload, return and final-store checks remain active. This validates
a supplied sequence, without proving independent observer confinement.
A mismatched input register now refuses before any save. A late computed
payload mismatch still retains earlier writes in the isolated fixture.
Discard that image. No rollback or title admission is implied.

## PLAY-03 entry stack replay

The title header independently confirms a 256 KiB stack request. The
selected ReXGlue path (f5337cdc with local runtime changes) is
Runtime::LoadXexImage → UserModule header cache → SetExecutableModule
→ deferred dispatch worker → KernelState::PrepareModuleLaunch
→ suspended main XThread with the module entry and no trampoline.
Create allocates the stack, TLS and PCR, then ThreadState seeds r1 with
the exclusive high bound and r13 with the PCR. After binding, thread
notification and APC delivery precede direct dispatch. The separate
dispatcher call-frame adjustment does not occur on that direct path.
Edge can prepare a suspended thread too, but its module notifications
and CPU call path cannot independently attest this direct handoff.

Two local SDK builds agreed when exercised with Memory, the stack heap
and ThreadState alone. Both use a bottom-up search with 64 KiB pages.
The local scalar initialization change leaves the r1 and r13 assignments
intact. The empty range is a control. SetExecutableModule starts a 128 KiB
XHostThread for deferred dispatch before the main thread. Its two guards
bring the occupied span to 256 KiB. Replaying this allocation first moved
the main SP by exactly that amount in both SDK builds and in the
[GuestThread](../../runtime/horizon/guest.h) replay. Earlier audio or
graphics worker stacks depend on configuration and remain unqualified.

The opt-in path searches Space for the first available guarded interval.
It matched both bounds, 16-byte aligned SP, RW stack fill and inaccessible
guards in both layouts. All six static stores fit, covering
40 disjoint bytes. Neither fixed image word intersects this allocation.
No original instruction was run.

The [fixture](../../tests/native-image-binding/fence.cpp) uses an independent
size and authored stores. PrefixAuthority now checks SP and the saved
creation view even if a caller regenerated consistent grants after moving
SP or recommitting the stack. Execution pins the allocations, including
the guards, until scope exit. Cleanup retires them. Ordinary fixture
headroom and all SP transition checks remain in force.

Only the replay owns this mapping. Its thread ID, module lease, PCR, TLS
and register defaults are synthetic. The original owner count remains
zero of eight. Establish the module's actual preceding heap reservations,
TLS layout and any pre-dispatch effects before transferring this result.
The two image words still need live RW ownership, initial bytes, generation
and observer ordering. No title admission or hardware result follows.

## PLAY-04 module entry

A host observation used the existing authored TLS fixture with a 28-byte
template, 64 slots, the declared stack size and a host-only entry callback.
In ReXGlue tool mode without optional audio or graphics workers,
SetExecutableModule created the dispatch worker first. PrepareModuleLaunch
returned the suspended main thread. Its stack matched the PLAY-03 worker
layout. Direct dispatch reached the callback with r1 unchanged, r13 pointing
to the PCR, zero r2, r3 and LR. A separate instrumented thread
observed zero r28–r31 after delivery and an empty user APC queue around
OnThreadExecute and DeliverAPCs.
These observations share SDK semantics. Edge also processes notifications
and APCs before dispatch, with different module callback behavior.

[Binding::prepare_thread](../../runtime/horizon/native_image_binding.h)
pins the admitted template mapping until thread cleanup. The guest TLS
copy has 28 static bytes followed by 256 zeroed dynamic bytes. The older
32-byte fixture remains available. The [thread](../../runtime/horizon/guest.h)
checks both PCR stack bounds as well as TLS and self links. The direct
terminal-store prefix validates a zero saved LR independently of the
nonzero control exit. Helpers retain their matched return checks.
The [fence](../../tests/native-image-binding/fence.cpp) uses a nonzero
authored template to detect missing copies and slot overlap.

Two saved title representations agree on both word preimages and the TLS
template. Both words lie in one PE section marked RW. This establishes
source contents only. The [observer gap](title-writer-observer-contract.md)
remains. Capture the module identity and allocation sequence before resume,
then sample the same stack, TLS, PCR and image generations at a host stop
before the first PPC operation. Account for queued routines and observers
through both writes. A callback snapshot alone cannot establish that window.
No title plan was admitted and no original instruction executed.
