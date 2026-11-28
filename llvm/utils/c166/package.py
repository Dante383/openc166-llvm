#!/usr/bin/env python3
"""Check and archive an openc166-llvm release package.

The prefix holds clang (installed with the distribution components
"clang;clang-resource-headers") and openc166 (installed with cmake
--install, which puts the C runtime in share/openc166/runtime, where
clang looks for it):

  bin/clang, bin/openc166
  lib/clang/<major>/include/...
  share/openc166/runtime/...

This script adds bin/clang.cfg, which makes C166 clang's default target
(clang reads it from its own directory; --target still overrides it), the
README and licences, compiles and links a few C
programs with the prefix's own clang to check it, and writes
<name>.tar.xz (or <name>.zip on Windows) with the prefix as <name>/.
"""

import argparse
import os
import shutil
import subprocess
import sys
import tarfile
import tempfile
import zipfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
LLVM_ROOT = HERE.parents[2]

PROGRAM = r"""
#include <stdio.h>
#include <string.h>
#include <math.h>

static char buf[32];

int main(void) {
    long x = 100000;
    double d = sqrt(2.0);
    strcpy(buf, "openc166");
    printf("%s %ld %d\n", buf, x / 7, (int)(d * 1000));
    return 0;
}
"""

# A memory model with the options its memory map needs: the far-data
# models' near and huge data in on-chip RAM-sized ranges (only linked).
FAR_DATA = ["-Wl,--class,CNEAR=0E000h-0EFFFh",
            "-Wl,--class,CHUGE=0D000h-0DFFFh"]
MODELS = {
    "tiny": [],
    "small": [],
    "medium": FAR_DATA,
    "large": FAR_DATA,
    "huge": FAR_DATA,
}


def exe(prefix: Path, name: str) -> Path:
    suffix = ".exe" if os.name == "nt" else ""
    return prefix / "bin" / (name + suffix)


def configure(prefix: Path) -> None:
    # clang's other driver names: C166 is C only, and on Windows each is a
    # full copy of clang.exe.
    for name in ("clang++", "clang-cl", "clang-cpp"):
        path = exe(prefix, name)
        if path.is_symlink() or path.exists():
            path.unlink()
    (prefix / "bin" / "clang.cfg").write_text("--target=c166\n")


def check(prefix: Path) -> None:
    clang = exe(prefix, "clang")
    for tool in (clang, exe(prefix, "openc166")):
        if not tool.is_file():
            sys.exit(f"missing {tool}")
    if not (prefix / "share/openc166/runtime/cstart.a66").is_file():
        sys.exit("missing share/openc166/runtime/cstart.a66")
    # Run from outside any source tree, with nothing in the environment
    # that would point clang elsewhere.
    env = {k: v for k, v in os.environ.items()
           if k not in ("OPENC166_RUNTIME", "CPATH", "C_INCLUDE_PATH")}
    env["PATH"] = str(prefix / "bin") + os.pathsep + env.get("PATH", "")
    with tempfile.TemporaryDirectory() as tmp:
        src = Path(tmp) / "main.c"
        src.write_text(PROGRAM)
        subprocess.run([str(clang), "--version"], check=True, env=env)
        for model, extra in MODELS.items():
            out = Path(tmp) / f"{model}.hex"
            # No --target: clang.cfg has it.
            cmd = [str(clang), f"-mabi={model}", "-Os",
                   str(src), "-o", str(out), *extra]
            print("+", " ".join(cmd), flush=True)
            subprocess.run(cmd, check=True, env=env, cwd=tmp)
            text = out.read_text()
            if not text.startswith(":") or ":00000001FF" not in text:
                sys.exit(f"{out.name} is not an Intel HEX file")
            print(f"  {model}: {len(text.splitlines())} records")


def add_docs(prefix: Path, openc166_license: Path) -> None:
    shutil.copyfile(HERE / "README.package.md", prefix / "README.md")
    licenses = prefix / "licenses"
    licenses.mkdir(exist_ok=True)
    shutil.copyfile(LLVM_ROOT / "llvm/LICENSE.TXT",
                    licenses / "LLVM-LICENSE.txt")
    shutil.copyfile(openc166_license, licenses / "openc166-LICENSE.txt")


def archive(prefix: Path, name: str, out_dir: Path) -> Path:
    out_dir.mkdir(parents=True, exist_ok=True)
    if os.name == "nt":
        path = out_dir / f"{name}.zip"
        with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED,
                             compresslevel=9) as z:
            for f in sorted(prefix.rglob("*")):
                z.write(f, Path(name) / f.relative_to(prefix))
    else:
        path = out_dir / f"{name}.tar.xz"
        with tarfile.open(path, "w:xz", preset=9) as t:
            t.add(prefix, arcname=name)
    print(f"{path}: {path.stat().st_size / 1e6:.1f} MB")
    return path


def main() -> None:
    p = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    p.add_argument("prefix", type=Path)
    p.add_argument("--name", help="archive name (no archive without it)")
    p.add_argument("--out", type=Path, default=Path("dist"))
    p.add_argument("--openc166-license", type=Path)
    args = p.parse_args()
    prefix = args.prefix.resolve()
    configure(prefix)
    check(prefix)
    if args.name:
        if not args.openc166_license:
            sys.exit("--name needs --openc166-license")
        add_docs(prefix, args.openc166_license)
        archive(prefix, args.name, args.out)


if __name__ == "__main__":
    main()
