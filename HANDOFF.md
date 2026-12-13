# T225 closure on Apple Silicon

Branch `research/switch-horizon-feasibility`. Baseline T165 `7ad2549`.
T185 `9dbd691` → T205 `54262f6` → T225 `9c1fab4` → launcher fix
`3680f5f744127474817e6406fd28644bc8e3b77a`. **T225 PARTIAL. Relink into a clean bundle and run both controls. Hold T226.**

## Established evidence

* [T185](docs/research/mac-xbox-trace-acquisition.md) distinguishes desktop
  initialization, ELF loader failure and synthetic XEX startup stalls.
* [T205](docs/research/xenia-edge-scalar-controls.md) establishes guest
  checkpoints and scheduler exits on stock Linux Edge. Four saved logs pass
  the register checks. They do not contain the required A64 JIT stream.
* [T225](docs/research/xenia-edge-mac-activation.md) defines the capture limits.
  A subsequent Mac Unicorn receipt matches both synthetic controls. The launcher
  fix preserves nested source directories including tools/build, redirects logs
  directly and avoids process substitution. No complete Mac JIT pair is verified.
  The earlier temporary run is missing. On 2026-12-13 Metal compiled and linked
  a fresh shader, and Slang reported 2026.8. The launcher stopped before build
  at converter signature verification. See the T225 closure record below
  the Mac execution instructions in the linked research note. The operator
  subsequently confirmed both signature checks passed in ordinary Terminal.
  Desktop build 57544a7 passed arm64 and signature checks. The positive
  attempt timed out at the empty-profile prompt. Mismatch reached guest exit 1
  but logged incorrect addresses. At 3dfd6fd both changes compiled, but the
  copied app contained a stale MacOS/xenia.log. Strict verification failed
  before either guest started. Do not copy a previously launched app.
  Reuse the patched objects with [edge_relink.py](tests/trace-evidence/edge_relink.py)
  and the launcher verification and capture steps. Keep both prior sessions
  intact. Only use the full build command below if the objects are unavailable.

## Focused checks

Use Python 3.10+ and a clean, standalone has207/xenia-edge checkout at
`218284ca4e14aa8a12989ea67441d4a8216eaf5e` in EDGE_SOURCE. ReXGlue is
outside this experiment. Its separate baseline and patch sets live in
[SDK locks](tools/sdk/README.md).

```sh
python3 tests/trace-evidence/test_trace.py
python3 tests/trace-evidence/test_edge_xex_probe.py
bash -n tests/trace-evidence/edge_mac_trace.sh
git -C "$EDGE_SOURCE" apply --check "$PWD/patches/xenia-edge/t205-a64-scalar32.patch"
python3 tools/check_public_tree.py
```

## Next authorized experiment only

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
```

Require matching input hashes, both oracle results, a signed arm64 executable
with recorded digest and both run.json stop values equal to
`main_guest_exit_logged`. Require guest exits 0 and 1 respectively, exact
ordered PCs including the mismatch target, matching thread and window, six
accesses versus two reads with no stores, and replay agreement. Preserve
driver, build, binary, oracle and verifier logs and both profiles privately.
A host termination code alone proves nothing about guest completion.

Stop on failed preflight, missing receipt, deadline, premature host exit,
event mismatch or incomplete capture. Record the first failure. Even a pass
qualifies only these bounded scalar controls. It cannot prove global lossless
logging or cross-thread order. Review both receipts before proposing T226.

G4 BLOCKED, G5 UNKNOWN, G8 BLOCKED. N-G4 BLOCKED, N-G5 PARTIAL, N-G8 BLOCKED.
Original title execution remains NO-GO.
