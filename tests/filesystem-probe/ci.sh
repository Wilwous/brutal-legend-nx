#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
set -euo pipefail
test "$(uname -m)" = aarch64
image=$(jq -r .image tests/switch-horizon/toolchain.json)
cd "$RUNNER_TEMP"
mkdir build artifact
python3 "$GITHUB_WORKSPACE/tests/filesystem-probe/fixture.py" build
docker run --rm --user "$(id -u):$(id -g)" --network none --read-only --cap-drop ALL \
  --security-opt no-new-privileges --pids-limit 128 --memory 2g --tmpfs /tmp:rw,size=128m \
  -v "$GITHUB_WORKSPACE:/src:ro" -v "$PWD/build:/build" -w /build \
  -e REVISION="$GITHUB_SHA" "$image" bash -ec '
    export PATH="$DEVKITPRO/devkitA64/bin:$DEVKITPRO/tools/bin:$PATH"
    make -f /src/tests/filesystem-probe/Makefile file-probe.nro
    aarch64-none-elf-readelf -h file-probe.elf > headers.txt
    grep AArch64 headers.txt
    aarch64-none-elf-nm -u file-probe.elf > undefined.txt
    if grep -E " U " undefined.txt; then exit 1; fi
  '
python3 - <<'PY'
import hashlib,json,os,pathlib,struct,zipfile
build=pathlib.Path("build");out=pathlib.Path("artifact")
elf=(build/"file-probe.elf").read_bytes()
assert elf[:6]==b"\x7fELF\x02\x01" and struct.unpack_from("<HH",elf,16)==(3,183)
data=(build/"file-probe.nro").read_bytes()
assert data[16:20]==b"NRO0"
size=struct.unpack_from("<I",data,24)[0]
assert 128<=size<len(data) and data[size:size+8]==b"ASET\0\0\0\0"
assets=[struct.unpack_from("<QQ",data,size+i) for i in (8,24,40)]
ranges=sorted((a,a+b) for a,b in assets if b)
assert all(56<=a<b<=len(data)-size for a,b in ranges)
assert all(a[1]<=b[0] for a,b in zip(ranges,ranges[1:]))
assert ranges[-1][1]==len(data)-size
assert assets[1][1]==0x4000 and assets[2][1]>=262144
for name in ("ordinary.bin","movie.bik"):
    assert (build/"romfs"/"resources"/name).read_bytes() in data
nacp=data[size+assets[1][0]:size+assets[1][0]+0x4000]
assert nacp[:512].split(b"\0",1)[0]==b"Brutal NX T550 File Probe"
assert nacp[512:768].split(b"\0",1)[0]==b"Wilwous"
assert nacp[0x3060:0x3070].split(b"\0",1)[0]==b"0.3.0-t550"
revision=os.environ["GITHUB_SHA"]
assert revision.encode() in data
nro=out/"brutal-nx-t550.nro";nro.write_bytes(data)
z=out/"brutal-nx-t550.zip"
with zipfile.ZipFile(z,"w",zipfile.ZIP_DEFLATED) as f:
    f.write(nro,"switch/brutal-nx-t550/brutal-nx-t550.nro")
    f.writestr("switch/brutal-nx-t550/REVISION",revision+"\n")
    for name in ("LICENSE","THIRD_PARTY_NOTICES.md"):
        f.write(pathlib.Path(os.environ["GITHUB_WORKSPACE"])/name,name)
row={"revision":revision,"elf_arch":"AArch64 PIE","unresolved_strong":0,
     "romfs_bytes":assets[2][1],"hardware":"PENDING"}
for p in (nro,z):
    row[p.name]={"bytes":p.stat().st_size,"sha256":hashlib.sha256(p.read_bytes()).hexdigest()}
(out/"inspection.json").write_text(json.dumps(row,indent=2)+"\n")
print(json.dumps(row,indent=2))
PY
cp build/{headers,undefined}.txt artifact/
(cd artifact && sha256sum brutal-nx-t550.{nro,zip} inspection.json headers.txt undefined.txt > SHA256SUMS && sha256sum -c SHA256SUMS)
