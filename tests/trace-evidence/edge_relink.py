#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Relink the pinned macOS Release target into a fresh application directory."""
import argparse
from pathlib import Path
import shlex
import shutil
import subprocess

APP = Path("bin/macOS/Release/Xenia-edge.app")
EXE = Path("Contents/MacOS/Xenia-edge")


def stage_bundle(previous, fresh):
    # A launched app may contain logs under Contents/MacOS. Never copy its
    # executable directory, old frameworks or resource seal into a new build.
    fresh.mkdir(parents=True, exist_ok=False)
    (fresh / EXE.parent).mkdir(parents=True)
    for name in ("Contents/Info.plist", "Contents/Resources/AppIcon.icns"):
        src = previous / name
        if not src.is_file() or src.is_symlink():
            raise ValueError(f"missing regular bundle input: {name}")
        (fresh / name).parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(src, fresh / name)


def link_plan(build, fresh):
    # Retain the generated compiler flags and link order, without executing
    # arbitrary shell text or redirecting any output into the first build.
    commands = subprocess.check_output(
        ["ninja", "-f", "build-Release.ninja", "-t", "commands", "xenia-app"],
        cwd=build, text=True)
    parts = [shlex.split(step) for step in commands.splitlines()[-1].split(" && ")]
    if len(parts) != 8 or parts[0] != [":"]:
        raise ValueError("unexpected pinned Ninja recipe")
    link, copy, sign = parts[1], parts[4], parts[6]
    old = build / APP
    edge = build.parent / "edge-source"
    converter = edge / ".metal-shader-converter/4.0-beta2/libmetalirconverter.dylib"
    if (Path(link[0]).name != "clang++" or link.count("-o") != 1
            or link[link.index("-o") + 1] != str(APP / EXE)
            or link[link.index("-arch") + 1] != "arm64"
            or copy[1:4] != ["-E", "copy_if_different", str(converter)]
            or sign != ["codesign", "--force", "--deep", "--sign", "-",
                        "--entitlements", str(edge / "xenia.entitlements"), str(old)]):
        raise ValueError("unexpected link inputs or signing rule")
    for suffix in ("emulator_window.cc.o", "libxenia-cpu-backend-a64.a"):
        files = [build / arg for arg in link if arg.endswith(suffix)]
        if len(files) != 1 or not files[0].is_file():
            raise ValueError(f"missing incremental input: {suffix}")
    link[link.index("-o") + 1] = str(fresh / EXE)
    return link, converter, sign[:-1] + [str(fresh)]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--a64-archive", type=Path)
    parser.add_argument("--startup-objects", type=Path)
    parser.add_argument("--plan-only", action="store_true")
    args = parser.parse_args()
    build = args.build.resolve()
    fresh = args.output.resolve() / APP
    link, converter, sign = link_plan(build, fresh)
    if args.a64_archive:
        index = link.index("obj/macOS/Release/libxenia-cpu-backend-a64.a")
        link[index] = str(args.a64_archive.resolve(strict=True))
    if args.startup_objects:
        from edge_startup_build import SOURCES
        objects = [str((args.startup_objects/(Path(src).name+'.o')).resolve(strict=True))
                   for src in SOURCES]
        # Resolve replacement definitions before the static archives.
        link[1:1] = objects
    print(shlex.join(link), flush=True)
    print(shlex.join(sign), flush=True)
    if args.plan_only:
        return
    stage_bundle(build / APP, fresh)
    subprocess.run(link, cwd=build, check=True)
    frameworks = fresh / "Contents/Frameworks"
    frameworks.mkdir()
    shutil.copy2(converter, frameworks / converter.name)
    subprocess.run(sign, check=True)


if __name__ == "__main__":
    main()
