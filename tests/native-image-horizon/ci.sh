#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
set -euo pipefail
test "$(uname -m)" = aarch64
python3 tests/native-image-binding/test_fixture.py
image=$(jq -r .image tests/switch-horizon/toolchain.json)
cd "$RUNNER_TEMP"
mkdir cli sdk simde build artifact
curl -fsSL --retry 2 -o cli/release.zip https://github.com/rexglue/rexglue-sdk/releases/download/v0.10.0/rexglue-sdk-0.10.0-linux-arm64.zip
echo 'feeeccedc1c0c8b4737c0e847e814314dcb89db5a6fecd3c14e32df8bb79d0a6  cli/release.zip' | sha256sum -c -
unzip -q cli/release.zip -d release
exe=$(find "$PWD/release" -type f -name rexglue)
test -f "$exe"
chmod +x "$exe"
ln -s "$exe" cli/rexglue
export LD_LIBRARY_PATH="$(dirname "$exe")/../lib:$(dirname "$exe")"
curl -fsSL --retry 2 https://codeload.github.com/rexglue/rexglue-sdk/tar.gz/f5337cdc947ff6d4c4196737e2c807a48f2a1fc2 | tar xz --strip-components=1 -C sdk
curl -fsSL --retry 2 https://codeload.github.com/simd-everywhere/simde/tar.gz/71fd833d9666141edcd1d3c109a80e228303d8d7 | tar xz --strip-components=1 -C simde
cp -R simde/simde sdk/include/
(cd sdk && git apply --include=include/rex/platform.h "$GITHUB_WORKSPACE/patches/rexglue-sdk/horizon-leaf.patch")
# The host SDK lock includes the checked exception/allocation patch.
(cd sdk && git apply --include=src/kernel/xboxkrnl/xboxkrnl_rtl.cpp "$GITHUB_WORKSPACE/patches/rexglue-sdk/0010-allocation-and-exception-failures.patch")
echo 'ad066debed2e5ae79274c79a926fddf05ad61ef77356a880e28c80049d9f938c  sdk/include/rex/platform.h' | sha256sum -c -
echo '061c858a9dad573a55365cbda4239ee748d3f951b468216377aca9ecd1e55e29  sdk/include/simde/simde-common.h' | sha256sum -c -
python3 "$GITHUB_WORKSPACE/tests/native-image-binding/run.py" --cross-inputs --workdir data --toolchain cli --sdk-source sdk || {
  tail -n 40 data/generation.{stderr,stdout} || true
  exit 1
}
docker pull --platform linux/arm64 "$image"
docker run --rm --user "$(id -u):$(id -g)" --platform linux/arm64 --network none --read-only --cap-drop ALL \
  --security-opt no-new-privileges --pids-limit 128 --memory 2g --tmpfs /tmp:rw,size=128m \
  -v "$GITHUB_WORKSPACE:/src:ro" -v "$PWD/sdk:/toolchain:ro" \
  -v "$PWD/data:/data:ro" -v "$PWD/data/input/generated:/generated:ro" \
  -v "$PWD/build:/build" -w /build "$image" bash -ec '
    export PATH="$DEVKITPRO/devkitA64/bin:$DEVKITPRO/tools/bin:$PATH"
    aarch64-none-elf-g++ --version
    make -j2 -f /src/tests/native-image-horizon/Makefile ICON= all
    python3 /src/tests/native-image-horizon/inspect_nro.py
  '
cd artifact
cp ../build/probe.nro brutal-nx-t280.nro
cp ../build/inspection.json ../data/identities.json "$GITHUB_WORKSPACE"/{LICENSE,THIRD_PARTY_NOTICES.md,tests/switch-horizon/toolchain.json} .
echo "$GITHUB_SHA" > REVISION
sha256sum brutal-nx-t280.nro *.json LICENSE THIRD_PARTY_NOTICES.md REVISION > SHA256SUMS
sha256sum -c SHA256SUMS
