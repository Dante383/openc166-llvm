# openc166-llvm

A C compiler for the Infineon C166/C167 and ST10: Clang with a C166 back
end, from [openc166-llvm](https://github.com/Dante383/openc166-llvm), and
[openc166](https://github.com/Dante383/openc166), which assembles and links
its output. It compiles C99 with the TASKING C166 Classic extensions and
calling convention.

- `bin/clang`: the compiler (only the C166 target).
- `bin/clang.cfg`: makes C166 the default target (`--target=` still
  picks another).
- `bin/openc166`: the assembler and linker that `clang` runs to link.
- `share/openc166/runtime`: startup code, runtime helpers and the C library
  for each memory model, found by `clang` by itself.
- `lib/clang/*/include`: Clang's headers, `<c166.h>` (TASKING intrinsics)
  and `<reg167.h>`/`<regc167cs.h>` (registers).

## Use

Put `bin/` on `PATH`, or call `bin/clang` by its path:

```sh
clang --target=c166 -Os main.c util.c -o prog.hex \
  -Wl,--class,CPROGRAM=0F200h-0F8FFh,--class,CNEARROM=0F200h-0F8FFh \
  -Wl,--class,CNEAR=0F900h-0FBBFh
```

- `-mabi=` picks TASKING's memory model: `small` (the default), `tiny`,
  `medium`, `large` or `huge`.
- `-Wl,` passes options to openc166, such as `--class` for where code and
  data go in memory, and `-l` for a listing.
- `clang -c` writes an A166 assembly module; `-S` does the same.

The user guide, with the TASKING keywords, the memory models and how calls
work, is openc166's
[docs/c-compiler.md](https://github.com/Dante383/openc166/blob/main/docs/c-compiler.md).

## Licences

Clang and LLVM: Apache 2.0 with LLVM exceptions (`licenses/LLVM-LICENSE.txt`).
openc166 and its runtime: `licenses/openc166-LICENSE.txt`.
