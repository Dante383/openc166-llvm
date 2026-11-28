# openc166-llvm

A C compiler for the Infineon C166/C167 and ST10: LLVM and Clang with a
C166 back end. It compiles C99 with the TASKING C166/ST10 Classic
extensions and calling convention to A166 assembly, which
[openc166](https://github.com/Dante383/openc166) assembles and links with
its startup code, runtime and C library.

This is a fork of [llvm-project](https://github.com/llvm/llvm-project);
the work is on the `c166` branch, based on LLVM 23.1.6. LLVM's own README
is [README.md](../README.md).

## Download

[Releases](https://github.com/Dante383/openc166-llvm/releases) have
packages for Linux (x86-64, arm64), Windows (x86-64) and macOS (arm64, 11 and later)
with `clang`, `openc166` and the C runtime. Unpack one, put its `bin/` on
`PATH`, and:

```sh
clang -Os main.c util.c -o prog.hex \
  -Wl,--class,CPROGRAM=0F200h-0F8FFh,--class,CNEARROM=0F200h-0F8FFh \
  -Wl,--class,CNEAR=0F900h-0FBBFh
```

The packaged `clang` targets C166 by default (`--target=c166` elsewhere).

## Documentation

- openc166's [C compiler guide](https://github.com/Dante383/openc166/blob/main/docs/c-compiler.md):
  memory models, TASKING keywords and intrinsics, the C library, calls.
- [C166.md](../C166.md): what the back end does, how to build and test it,
  and what changes outside the target.
- openc166's [design notes](https://github.com/Dante383/openc166/blob/main/docs/c-compiler-design.md).
