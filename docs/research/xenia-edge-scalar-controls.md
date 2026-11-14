# Xenia Edge scalar PPC controls, T186–T205

## Executed controls

The T185 local commit was recovered with its original parent. The active
executor was Linux x86-64. The Apple M1 GUI, private game input, and retained
Mac build outputs were unavailable to this cycle.

The verified Xenia Edge 218284c Linux AppImage (source revision
`218284ca4e14aa8a12989ea67441d4a8216eaf5e`) ran against a cookie-protected
virtual X server over TCP in the isolated executor. Its SHA-256 was
`b4cc54ee219005533a96a711932b2799f4a7de4baf48f0b87897a698cb6342b7`.
This route resolved the earlier AF_UNIX and GTK launch dependency. A Vulkan
instance diagnostic `ErrorIncompatibleDriver` occurred even with the null
graphics backend selected. Both workloads continued through the loader and
the scheduler. This experiment exercised the CPU path.

| Synthetic input | Release Edge x86-64, two runs each | Independent PPC32 oracle |
| --- | --- | --- |
| Positive | BE word checks branch to `T205_PPC_PASS`, then `ExTerminateThread(0)` and scheduler exit | Six exact target accesses. Final BE words `55667788 99AABBCC` and equal r5/r7 |
| Negative | The first expected word differs by one bit. Execution branches to `T205_PPC_MISMATCH`, then `ExTerminateThread(1)` and scheduler exit | Two target reads and zero stores. The final bytes remain `11223344 AABBCCDD` |

The log linked launch entry `0x82010000`, main thread ID 6, and one
consistent handle per run. The host process was stopped after the scheduler
exit record was written to the log file. This host status is separate from
the guest exit code. A prior attempt stopped on the stdout copy of the exit
record and truncated the file. The retained runs wait for the file record.

The fixture uses the upstream XEX builder at the pinned revision. Its payload
has separate code, adjacent RW pages and a read-only message page. Moving the
messages out of code removed the earlier precompiler's attempt to decode
string bytes. Both controls resolved DbgPrint and ExTerminateThread through
the kernel import table. The previous Mac ELF crash is consistent with an
upstream loader path issue. The pinned ELF loader creates an ElfModule, while
the subsequent finish path calls an XEX continuation through a reinterpret
cast. That source finding and the T185 stack do not isolate the exact
faulting operation on the Mac.

## Instrumentation and limits

`--enable-itrace` and `--enable-dtrace` set
`XENIA_ENABLE_ITRACE` and `XENIA_ENABLE_DTRACE` in CMake. The pinned
Release workflow leaves both off. The runtime mask `3` selects instruction
and data logging only when compiled in. Instruction tracing emits PPC
disassembly comments with source PCs. Data tracing is tied to the
backend's emitted operations and can also log register context accesses.
The stock Linux run with mask 3 had no JIT data or instruction records.

The four stock runs used `log_lr_at_instruction` around the six fixed
synthetic access sites and the end boundary. Each checkpoint verifies
the prior and subsequent register values and their order on the same
logged guest handle. The fixed program links checkpoint tags to PCs.
Separately, Unicorn 2.1.4 executed the bytes from each generated XEX payload
before the first HLE call, recording guest PCs, addresses, widths, read
values and write values. It verified final registers and backing bytes.
The XEX generator and oracle can be rerun with
[edge_xex_probe.py](../../tests/trace-evidence/edge_xex_probe.py).

The [A64 patch](../../patches/xenia-edge/t205-a64-scalar32.patch) extends
the existing scalar 32-bit data hook with explicit source PC, effective
address, guest thread ID and correctly ordered scalar value. The operation
and width come from the load/store emitter. It carries the PC and address
in the existing native argument register, and leaves the other width
handlers alone. Patch application and the Xbyak method signature were
checked against pinned source. **The patch remains uncompiled and
unexecuted on Apple Silicon.** A separate Linux source configure reached
dependency discovery and stopped at missing `gtk+-x11-3.0` development
metadata. It is an x86-64 environment and has no macOS SDK.

The scalar validator accepted expected positive and negative records.
It refused deleted, duplicate, reordered and malformed data events,
incorrect addresses, widths and values, wrong PC/thread identity, and
truncated windows. Log format tests use synthetic records. The original
Linux logs verify the register checkpoint lane. The patched JIT lane
requires a new execution receipt.

Coverage remains **PARTIAL**. A64 scalar trace hooks after a load or store
show returned or stored values. Before values for these synthetic locations
are reconstructed from the initial read and replay. Failure paths may
bypass those hooks. MMIO and reservations have other paths, and there is
no complete accounting for vector accesses, aliases, loader/HLE code or DMA.
Plain CVar tracing does not establish module ownership, allocations or rights,
thread generations, PCR/TLS, APC order, exception continuation, or loss
counters. The finite expected sequence detects omitted synthetic events.
Cross-thread capture ordering and independent transport accounting remain
open. See the [T65 requirements](startup-trace-envelope.md).

## Mac-local reproduction

Run the launcher below in a Terminal window in the logged-in ARM64 macOS
desktop. Use the retained clean Edge checkout with its pinned submodules,
Slang and Metal Shader Converter cache. Set `EDGE_PYTHON` to an existing
Python 3.10+ executable if the system default is older. The launcher copies
the existing sources and dependency cache, puts its venv and CMake output
in a new private directory, verifies the app signature and executes only
the original synthetic controls.

```sh
bash tests/trace-evidence/edge_mac_trace.sh /path/to/pinned/xenia-edge /path/to/new-run
```

The CMake flags and dependency requirements were checked at the pinned
revision. Meson >=1.4 and Ninja are required by the Apple Mesa-to-DXIL
configuration. The per-run venv also supplies Mako, PyYAML and packaging to
Mesa's Python code generation. The output contains tool versions, compiler
logs, binary hash, dependency list and one transcript per control. Use
`verifier.log` and both `xenia.log` files to judge the actual Mac result.

## Title and alternative routes

No original game launch occurred in this cycle. Both startup write regions
remain unobserved. Initial bytes, reservation and commitment, owner and RW
rights, first accesses, import lifetimes, PCR/TLS and APC delivery are
unknown. The synthetic runs do not change the NativeImagePlan admission,
virtual-tail, or exception prerequisites from
[T185](mac-xbox-trace-acquisition.md).

The 64-bit macOS release from
[Double Fine](https://doublefine.itch.io/brutal-legend/purchase) is a candidate
for an Intel/Rosetta smoke test once a lawful copy's Mach-O slices and
dependencies are inspected. [Apple documents Rosetta](https://developer.apple.com/documentation/apple-silicon/about-the-rosetta-translation-environment)
for Intel macOS apps on Apple Silicon. Windows Direct3D 9 with a lawful
DRM-free copy and a compatibility runtime remains a separate Switch
experiment. The Linux Steam entry is an x86 program and would need CPU
translation on Switch Linux. Controller, audio, resource parity and real
title execution were untested. The native Horizon work provides reusable
platform services. A PC binary would require its own desktop ABI and graphics
bridge, and gives no Xbox startup observations. See
[T185's platform comparison](mac-xbox-trace-acquisition.md#pc-alternative).

Original title execution in the Horizon runtime stays **NO-GO**.
G4 **BLOCKED**, G5 **UNKNOWN**, G8 **BLOCKED**.
N-G4 **BLOCKED**, N-G5 **PARTIAL**, N-G8 **BLOCKED**.
The next action is the Mac-local positive and negative JIT trace run.
