#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (c) 2026 Wilwous
# Run from the logged-in macOS desktop terminal with a separate Edge checkout.

set -euo pipefail
umask 077

if [[ $# != 2 ]]; then
    printf 'Usage: %s EDGE_SOURCE NEW_OUTPUT_DIRECTORY\n' "$0" >&2
    exit 2
fi
if [[ $(uname -s) != Darwin || $(uname -m) != arm64 ]]; then
    printf 'Run this launcher in the logged-in Apple Silicon macOS session.\n' >&2
    exit 2
fi

repo=$(cd "$(dirname "$0")/../.." && pwd -P)
source_dir=$(cd "$1" && pwd -P)
output_arg=$2
case "$output_arg" in /*) ;; *) output_arg="$PWD/$output_arg" ;; esac
revision=218284ca4e14aa8a12989ea67441d4a8216eaf5e
patch="$repo/patches/xenia-edge/t205-a64-scalar32.patch"
capture_patch="$repo/patches/xenia-edge/t225-capture.patch"
probe="$repo/tests/trace-evidence/edge_xex_probe.py"
if [[ $(git -C "$source_dir" rev-parse HEAD) != "$revision" ||
      -n $(git -C "$source_dir" status --porcelain --untracked-files=no) ]]; then
    printf 'Use a clean separate Edge checkout at %s with its pinned dependencies.\n' "$revision" >&2
    exit 2
fi
if [[ ! -d "$source_dir/.git" || -L "$source_dir/.git" ]]; then
    printf 'The Edge source must be a standalone checkout with its own .git directory.\n' >&2
    exit 2
fi
if [[ $(stat -f '%u' /dev/console) != "$(id -u)" ]] ||
   ! launchctl print "gui/$(id -u)" >/dev/null 2>&1; then
    printf 'Use Terminal in the active macOS desktop session.\n' >&2
    exit 2
fi
python_bin=${EDGE_PYTHON:-python3}
"$python_bin" -c 'import sys; assert sys.version_info >= (3, 10), "Python 3.10 or later required"'
xcrun --sdk macosx --show-sdk-path
clang_bin=$(xcrun --find clang)
clangxx_bin=$(xcrun --find clang++)
if ! xcrun --sdk macosx metal --version || ! xcrun --sdk macosx --find metallib; then
    printf 'The selected Xcode toolchain needs its Metal component. See the pinned Edge macOS build instructions.\n' >&2
    exit 2
fi
# Edge's msc command returns early on a cache hit. Apply the same strict
# verification before copying a cached library and before using the build copy.
verify_converter() {
    local library="$1/.metal-shader-converter/4.0-beta2/libmetalirconverter.dylib"
    if [[ -L "$library" || ! -f "$library" ]] ||
       ! codesign --verify --strict -R='anchor apple and identifier "com.apple.libmetalirconverter"' "$library"; then
        echo "Metal Shader Converter verification failed. Stopping before build." >&2
        return 1
    fi
}
if [[ -e "$source_dir/.metal-shader-converter/4.0-beta2/libmetalirconverter.dylib" ]]; then
    verify_converter "$source_dir"
fi
git -C "$source_dir" apply --check "$patch"
mkdir "$output_arg"
out=$(cd "$output_arg" && pwd -P)
if [[ "$out/" == "$source_dir/"* || "$out/" == "$repo/"* ]]; then
    rmdir "$out"
    printf 'Place the new output directory outside both checkouts.\n' >&2
    exit 2
fi
printf 'Capture logs in %s\n' "$out"
exec > "$out/driver.log" 2>&1

"$python_bin" -m venv "$out/venv"
export PATH="$out/venv/bin:$PATH"
export PYTHONDONTWRITEBYTECODE=1
python -m pip install cmake==4.2.3 meson==1.9.2 ninja==1.13.0 Mako==1.3.10 PyYAML==6.0.3 packaging==25.0 unicorn==2.1.4
python -c 'import mako, packaging, yaml, unicorn; print("Unicorn", unicorn.__version__)'
{
    sw_vers
    uname -m
    git -C "$source_dir" rev-parse HEAD
    git -C "$source_dir" submodule status --recursive
    "$clang_bin" --version
    xcrun --sdk macosx --show-sdk-version
    xcrun --sdk macosx metal --version
    cmake --version
    meson --version
    ninja --version
    python -m pip list
    shasum -a 256 "$patch" "$capture_patch" "$repo/patches/xenia-edge/t226-producer.patch" \
        "$repo/tests/trace-evidence/edge_integrity.h" "$repo/patches/xenia-edge/t227-store-operand.patch"
} > "$out/tool-versions.log"

# Exclude only root build outputs. Edge tracks tools/build and submodule build directories.
mkdir "$out/edge-source"
# Clone files on APFS. Copy symlinks as links, never share writable inodes.
(
    shopt -s dotglob nullglob
    entries=()
    for entry in "$source_dir"/*; do
        case "${entry##*/}" in
            build|build-*|scratch) if [[ -d "$entry" ]]; then continue; fi ;;
        esac
        entries+=("$entry")
    done
    /bin/cp -cRP "${entries[@]}" "$out/edge-source/"
)
cd "$out/edge-source"
# Use the upstream macOS dependency set and reuse initialized submodules.
submodule_paths=$(git config -f .gitmodules --get-regexp '^submodule\..*\.path$' | cut -d ' ' -f 2-)
required_submodules=()
while IFS= read -r path; do
    if [[ -n "$path" && "$path" != third_party/DirectXShaderCompiler ]]; then
        required_submodules+=("$path")
    fi
done <<< "$submodule_paths"
if [[ ${#required_submodules[@]} == 0 ]]; then
    printf 'Could not read the pinned submodule list.\n' >&2
    exit 2
fi
git submodule update --init --checkout --depth=1 --jobs "${EDGE_BUILD_JOBS:-4}" -- "${required_submodules[@]}"
git submodule update --init --checkout --recursive --depth=1 --jobs "${EDGE_BUILD_JOBS:-4}" -- third_party/wxWidgets
git submodule status --recursive > "$out/submodules.log"
git apply --check "$patch"
git apply "$patch"
git apply --check "$capture_patch"
git apply "$capture_patch"
git apply "$repo/patches/xenia-edge/t226-producer.patch"
git apply "$repo/patches/xenia-edge/t227-store-operand.patch"
cp "$repo/tests/trace-evidence/edge_integrity.h" src/xenia/cpu/backend/a64/
python xenia-build.py slang
python xenia-build.py msc
verify_converter "$PWD"
python "$probe" generate "$PWD" "$out/fixtures"
(
    cd "$out/fixtures"
    shasum -a 256 -c <<'HASHES'
a81ab7abf96372d30159c41355884f39e98bd696ef30ef211f71aa3c5b0ac3ea  pass.xex
243d7b2af80f153713e5a2a0c955647ef7928b17b8a4edb8c0115de8049de8a9  mismatch.xex
HASHES
    shasum -a 256 pass.xex mismatch.xex
) | tee "$out/input-sha256.log"
(
    for case in pass mismatch; do
        python "$probe" oracle "$out/fixtures/$case.xex" "$case"
    done
) | tee "$out/oracle.log"
build="$out/build"
cmake -S . -B "$build" -G 'Ninja Multi-Config' \
    -DCMAKE_C_COMPILER="$clang_bin" -DCMAKE_CXX_COMPILER="$clangxx_bin" \
    -DCMAKE_OBJC_COMPILER="$clang_bin" -DCMAKE_OBJCXX_COMPILER="$clangxx_bin" \
    -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=15.0 \
    -DPython3_EXECUTABLE="$out/venv/bin/python" \
    -DXENIA_ENABLE_ITRACE=ON -DXENIA_ENABLE_DTRACE=ON \
    -DXENIA_ENABLE_LTO=OFF -DXENIA_BUILD_TESTS=OFF -DXENIA_BUILD_MISC=OFF \
    2>&1 | tee "$out/configure.log"
python - "$build" <<'PY'
import runpy
import sys

runpy.run_path("xenia-build.py")["generate_version_h"](sys.argv[1])
PY
cmake --build "$build" --config Release --target xenia-app \
    --parallel "${EDGE_BUILD_JOBS:-4}" 2>&1 | tee "$out/build.log"

app="$build/bin/macOS/Release/Xenia-edge.app"
exe="$app/Contents/MacOS/Xenia-edge"
{
    file "$exe"
    test "$(lipo -archs "$exe")" = arm64
    shasum -a 256 "$exe"
    codesign --verify --deep --strict --verbose=2 "$app" || { cat "$out/binary.log" >&3; exit 1; }
    otool -L "$exe"
} 3>&2 > "$out/binary.log" 2>&1
pcs=$(python "$probe" pcs)

# Direct terminal launch keeps the actual child PID and an isolated cwd.
# A separate watcher stops only this process after persisting guest exit.
PYTHONPATH="$repo/tests/trace-evidence" python - "$exe" "$out" "$pcs" <<'PY'
from pathlib import Path
import json
import os
import secrets
import subprocess
import sys
import time

binary, base, pcs = sys.argv[1:]
base = Path(base)
from edge_integrity import WINDOWS, encode
startup = os.environ.get("EDGE_STARTUP_CONTROLS") == "1"
for case, config in WINDOWS.items():
    if startup and case not in ("pass", "mismatch", "loss"):
        continue
    fixture = "mismatch" if case == "mismatch" else "pass"
    window = secrets.token_hex(16)
    env = os.environ.copy()
    env.pop("T226_DROP_STACK", None)
    if case == "loss":
        env["T226_DROP_STACK"] = "1"
    profile = base / case
    profile.mkdir()
    env.pop("EDGE_STARTUP", None)
    if startup:
        env["EDGE_STARTUP"] = str(profile / "startup.log")
    spec = encode(config, window)
    env.update(T228_SPEC=spec, T226_WINDOW=window, T226_RECEIPT=str(profile / "producer.txt"))
    logfile = profile / "xenia.log"
    args = [
        binary, f"--storage_root={profile}", f"--log_file={logfile}",
        "--t225_skip_profile_prompt=true", "--gpu=null", "--apu=nop", "--hid=nop", "--discord=false",
        "--apply_patches=false", "--apply_title_update=false",
        "--cpu_trace_mask=3", "--log_level=3", "--flush_log=true",
        f"--log_lr_at_instruction={pcs}", str(base / "fixtures" / f"{fixture}.xex"),
    ]
    start = time.monotonic()
    stop = "host_exit"
    with (profile / "stdout.log").open("wb") as output:
        with subprocess.Popen(args, cwd=profile, env=env, stdout=output, stderr=output) as child:
            try:
                deadline = start + 30
                while True:
                    if logfile.is_file() and any(
                        b"GuestScheduler: exited tid=" in line and b"'Main XThread (" in line
                        for line in logfile.read_bytes().splitlines(keepends=True)
                        if line.endswith(b"\n")
                    ):
                        stop = "main_guest_exit_logged"
                        break
                    if child.poll() is not None:
                        break
                    if time.monotonic() >= deadline:
                        stop = "deadline"
                        break
                    time.sleep(0.05)
            finally:
                if child.poll() is None:
                    child.terminate()
                    try:
                        child.wait(timeout=3)
                    except subprocess.TimeoutExpired:
                        child.kill()
                        child.wait()
            result = {"spec": spec, "window": window, "stop": stop, "host_returncode": child.returncode,
                      "seconds": round(time.monotonic() - start, 3)}
            (profile / "run.json").write_text(json.dumps(result) + "\n", encoding="utf-8")
            print(f"{case}: {result}")
PY
(
    status=0
    for case in pass mismatch; do
        if [[ -f "$out/$case/xenia.log" ]]; then
            if python -u "$probe" verify "$out/$case/xenia.log" "$case" --jit a64 --receipt "$out/$case/run.json"; then
                if python -u "$repo/tests/trace-evidence/edge_integrity.py" "$out/$case" "$case"; then
                    echo "CASE_${case}=PASS"
                else
                    echo "CASE_${case}=FAIL integrity"
                    status=1
                fi
            else
                echo "CASE_${case}=FAIL"
                status=1
            fi
        else
            printf '%s: no Xenia log. See %s/%s/stdout.log and run.json.\n' "$case" "$out" "$case"
            status=1
        fi
    done
    if [[ "${EDGE_STARTUP_CONTROLS:-0}" == 1 ]]; then
        for case in pass mismatch loss; do
            python -u "$repo/tests/trace-evidence/edge_startup.py" "$out/$case" "$case" || status=1
        done
    else
        for case in loss bounded overflow incomplete; do
            python -u "$repo/tests/trace-evidence/edge_integrity.py" "$out/$case" "$case" || status=1
        done
    fi
    exit "$status"
) 2>&1 | tee "$out/verifier.log"
