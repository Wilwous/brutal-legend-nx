# Mac Xbox startup evidence acquisition, T166–T185

## Verified milestones

| Environment and input | Last observed result | Evidence scope |
| --- | --- | --- |
| Apple M1, macOS 15.7.7 (24G720), Edge ARM64, desktop launch with no input | Usable idle window after dismissing the empty-profile prompt. Preserved logs show guest-memory setup, processor, VFS and kernel initialization. | Host and emulator initialization |
| Same Edge revision, preserved synthetic ELF run | Metal presenter and 1280×720 surface initialized. The crash report shows SIGSEGV in `XexModule::LoadContinue()` via `FinishLoadingUserModule` during `PrepareLaunch`. | Loader failure before a demonstrated guest entry |
| Same Edge revision, preserved synthetic XEX runs | Title metadata read, followed by a stall during subsystem setup. Metal runs stopped logging after device creation. The null-GPU run requested the unsupported `apu=null` and fell back to auto before the timeout. | XEX metadata only |
| Same ARM64 bundle in a managed macOS shell | Both no-input and synthetic XEX launches returned SIGABRT before writing an emulator log. The PTY help attempt's crash stack ends in AppKit registration under wx initialization. | Managed launch context |
| Linux x86-64 AppImage built at the same commit | AppImage hash matched the release. The only tested launch path stopped in GTK initialization. The execution environment returned EPERM on AF_UNIX socket creation, so an isolated Xvfb server could not start. | Linux launch dependency |
| Xenon LLE, preserved macOS ARM64 build and isolated retries | Created RAM, host bridge and emulated devices. File logs show a missing NAND diagnostic followed by a pause at missing 1BL. The tested config did not select simulated 1BL. | LLE host startup, no ELF execution demonstrated |
| Unicorn 2.1.4, original scalar PPC32 | Guest completed. Two fresh runs matched the six-event oracle and memory replay. A deliberately omitted and renumbered read failed the oracle. | Single-context PPC32 access semantics |

The primary Edge bundle is from [has207 release 218284c](https://github.com/has207/xenia-edge/releases/tag/218284c),
commit `218284ca4e14aa8a12989ea67441d4a8216eaf5e`. The preserved DMG
SHA-256 matches the release asset digest
`dd6ecf88cf3b64e7c1e0348ff47852d2356fec235aa55e5d4033457b6fc5293b`.
The executable is a thin ARM64 Mach-O with macOS 15.0 minimum, mode `0755`,
an ad hoc signature and a bundled `libmetalirconverter.dylib` resolved from
`Contents/Frameworks`. Its SHA-256 is
`a8cb49cefb1fda0a40b30e8080237c6fd8326b97aac02f4280c45913a91fe31b`.
Deep strict verification succeeded on the isolated copy after excluding
the extra `xenia.log` generated inside the original bundle. A second
preserved ARM64 build identified itself as `edge@0b9bcb562` and passed
deep strict verification in place.

At the pinned revision, [argument handling](https://github.com/has207/xenia-edge/blob/218284ca4e14aa8a12989ea67441d4a8216eaf5e/src/xenia/base/cvar.cc)
registers `--help`, uses a blocking desktop dialog without a terminal on
stdin, and routes invalid flags through the same console-or-dialog decision.
The CVar set has no standalone `--version`; the GUI title supplies the build ID.
The dialog code provides an explanation for a piped 12-second timeout. The
original processes' dialog state was not recorded. To launch with no audio,
use `--apu=nop`. Per-run storage and log paths plus disabled patch and title
update application keep subsequent experiments reproducible.

The retained [Xenon revision](https://github.com/xenon-emu/xenon/tree/0284bbe6c8125935d97bf54ab3132089c6c65c8b)
has an ELF path and exact-effective-address MMU halt controls. An isolated
profile must actually load `[XCPU]` with its `ElfLoader` and `Simulate1BL`
values. The ARM64 binary did log a firmware pause with the submitted profiles,
so the native ELF/watchpoint route has no successful receipt. Upstream lists
small boot payloads and Linux among working inputs. Retail-game support remains
outside the demonstrated LLE scope.

## Scalar instrumentation and startup evidence

To reproduce the independent PPC-only check with Python and a separate package
environment:

```sh
python3 -m pip install --target /tmp/blnx-unicorn-2.1.4 unicorn==2.1.4
PYTHONPATH=/tmp/blnx-unicorn-2.1.4 python3 tests/trace-evidence/ppc_scalar_probe.py
python3 tests/trace-evidence/test_trace.py
```

The probe observes two 32-bit aligned reads, two writes and two readbacks
across adjacent emulated pages. It checks instruction PC, guest address,
width, direction, big-endian bytes, order, terminal PC, loaded registers, and
memory replay. Read hooks record backing bytes immediately before each guest
load. Write hooks supply store values. A separate final read confirms that
the writes took effect. The six events and omission test have a fixed oracle.
Collector numbering itself cannot detect a dropped event if the producer
renumbers the surviving events.

Edge has per-backend instruction, data and function logging controls. Its
[build switches](https://github.com/has207/xenia-edge/blob/218284ca4e14aa8a12989ea67441d4a8216eaf5e/CMakeLists.txt)
default off and the pinned release workflow uses the default Release build.
`cpu_trace_mask` only selects modes compiled into the binary. Its physical
page read callbacks can be one-shot. They are a different observation surface
from JIT access logging. The preserved log prefixes identify emulator/host
activity during initialization but supply no validated target-thread
generation or guest-PC/data join for the two title regions.

The original extracted XEX was available and previously verified in the
private Mac checkpoint. There is no private title launch receipt or confirmed
original PPC entry. The Linux continuation had no game data. The known
startup intervals' initial bytes, live allocation and commitment, current
RW rights, ownership, first readers and writers, guest PCs and thread IDs
remain unmeasured. Import-provider ordering, PCR/TLS, APC delivery, exception
continuation, cross-thread causal edges and per-producer loss receipts also
remain open. Vector and atomic accesses, aliasing, loader/HLE accesses and
device agents were outside the scalar probe. No title trace was submitted
to the [T65 validator](startup-trace-envelope.md). The probe is useful for
qualifying an instrumented emulator against a known sequence, with any
eventual emulator evidence scoped to that build and execution.

## PC alternative

[Double Fine](https://www.doublefine.com/games/support/brutal-legend/system-requirements)
documents Windows, macOS and Linux builds. Its [itch.io distribution](https://doublefine.itch.io/brutal-legend/purchase)
lists both 32-bit and 64-bit macOS packages and an Ubuntu package.
[SteamDB launch metadata](https://steamdb.info/app/225260/config/) lists the
Linux launcher as `Buddha.bin.x86`. Actual binary headers and dynamic
dependencies should be checked on the lawful copy used because package variants
can differ. The official Windows target uses Direct3D 9 and the Linux target
lists OpenGL 2.1. [GOG](https://www.gog.com/en/game/brutal_legend) offers a
DRM-free single-player edition and offline installers.

| Goal | Feasibility |
| --- | --- |
| Run the PC game on a Switch through a compatibility runtime | A plausible experiment with a lawful Windows copy and [Autorun](https://github.com/autorunhq/autorun/blob/main/documentation/technical.md), or the Linux build with a suitable x86 translator under Switch Linux. The title's graphics, audio, memory footprint, loading and frame pacing need measurement. There was no PC binary or Switch compatibility run in this cycle. |
| Deliver a native ARM64 Horizon application from a PC build | The x86 path exchanges Xbox XEX/PPC and Xenos work for CPU translation or recompilation, the desktop ABI, graphics, input and audio bridging. A renderer and resource audit requires a legitimate input. A publisher-authorized source build, if available, would materially change the scope. |
| Continue the current native research port | The project already has Horizon platform code and hardware-proven synthetic demos. The startup, ownership and exception evidence remains its critical dependency. PC compatibility does not answer these Xbox-specific questions. |

The quickest compatibility experiment and the native port are separate
deliverables. The PC route has credible options for the former. There is
insufficient evidence to call it substantially easier for the latter.

## T185 decision

Original title execution on Horizon remains **NO-GO**. Historical gates
remain G4 **BLOCKED**, G5 **UNKNOWN**, G8 **BLOCKED**. Native gates remain
N-G4 **BLOCKED**, N-G5 **PARTIAL**, N-G8 **BLOCKED**.

The next practical experiment is to build pinned Edge with instruction and
data trace enabled, then launch a valid standalone synthetic XEX from a
normal macOS desktop session using a fresh profile. Require independent guest
completion and matching address, PC, values and thread identity for a known
sequence before selecting private title input. The prior build stopped at
configuration because Meson >=1.4 and its Python Mako environment were
unavailable to CMake. Reuse the pinned checkout and existing dependency cache.
No Switch package or next stage is part of this checkpoint.
