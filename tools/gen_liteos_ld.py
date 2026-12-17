#!/usr/bin/env python3
"""gen_liteos_ld.py - expand a linker-script template into a plain linker script.

GNU ld does not run cpp on linker scripts: "#ifdef X" is parsed as an empty
symbol assignment and the guarded text is then emitted unconditionally (both
MEMORY blocks used to land, the later one winning - caught via
"redeclaration of memory region" warnings). So the conditionals live in the
.ld.in template and this script expands it at build time.

Two expansion modes:
  --cpp  (preferred) the template starts with #include "config.h" and is run
         through the toolchain's C preprocessor, so every #ifdef follows the
         build's Kconfig output. Nothing has to be listed per switch.
  default  a built-in expander for templates without #include. It supports the
         minimal cpp subset those templates use: #ifdef / #ifndef / #else /
         #endif with one condition name, nesting allowed; the defined names
         come from --cov.

Built-in expander stack entries are (cond_value, currently_emitting):
  cond_value          - whether this block's condition (or its else) is true
  currently_emitting  - whether lines inside the current branch are emitted

Shared by every target (the template supplies all target-specific layout).

Usage: gen_liteos_ld.py <input.ld.in> <output.ld> [--cov] [--cpp] [--include-dir <dir>] [--define NAME ...]
  --cpp           run the template through the C preprocessor instead of the
                  built-in expander. Use this when the template starts with
                  #include "config.h": every #ifdef then follows the build's
                  Kconfig output, so no per-switch option is needed.
  --include-dir   where "config.h" is looked up (the build's root_out_dir).
  --cov           define LOSCFG_TEST_KERNEL_COVERAGE (pick the #ifdef arm)
  --define NAME   define one more symbol for the #ifdef arms (repeatable);
                  hispark_hiditing passes --define LOSCFG_BOX

Unknown options are rejected rather than ignored, so a typo in BUILD.gn fails
the build instead of silently picking the wrong #ifdef arm.
"""

import subprocess
import sys


def preprocess(src, dst, include_dir):
    """Expand src with the C preprocessor.

    -P drops the #line markers (ld cannot parse them); -x assembler-with-cpp
    selects preprocessor mode without a C parser, so linker-script syntax such
    as "X = 4K;" and "." expressions is passed through untouched.
    """
    cmd = [
        "arm-none-eabi-gcc",
        "-E",
        "-P",
        "-x",
        "assembler-with-cpp",
        "-I" + include_dir,
        src,
        "-o",
        dst,
    ]
    proc = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    if proc.returncode != 0:
        sys.stderr.write(proc.stdout.decode("utf-8", "replace"))
        sys.exit("gen_liteos_ld.py: preprocessing failed for %s" % src)


def main():
    args = sys.argv[1:]
    if "--cpp" in args:
        rest = [a for a in args if a != "--cpp"]
        if len(rest) < 2:
            sys.exit("usage: gen_liteos_ld.py --cpp <in> <out> --include-dir <dir>")
        src, dst = rest[0], rest[1]
        include_dir = None
        opts = rest[2:]
        while opts:
            opt = opts.pop(0)
            if opt == "--include-dir" and opts:
                include_dir = opts.pop(0)
            else:
                sys.exit("gen_liteos_ld.py: unknown option %r" % opt)
        if include_dir is None:
            sys.exit("gen_liteos_ld.py: --cpp requires --include-dir")
        preprocess(src, dst, include_dir)
        return

    if len(args) < 2:
        sys.exit("usage: gen_liteos_ld.py <in> <out> [--cov] [--define NAME ...]")
    src, dst = args[0], args[1]
    defines = set()
    if "--cov" in args[2:]:
        defines.add("LOSCFG_TEST_KERNEL_COVERAGE")
    rest = args[2:]
    while "--define" in rest:
        i = rest.index("--define")
        if i + 1 >= len(rest):
            sys.exit("--define needs a symbol name")
        defines.add(rest[i + 1])
        del rest[i:i + 2]

    def outer_cond_true(stack):
        return all(cond for cond, _ in stack)

    stack = []

    out = []
    with open(src, "r") as f:
        for line in f:
            stripped = line.strip()
            if stripped.startswith("#ifdef"):
                name = stripped[len("#ifdef"):].strip()
                take = name in defines and outer_cond_true(stack)
                stack.append((take, take))
                continue
            if stripped.startswith("#ifndef"):
                name = stripped[len("#ifndef"):].strip()
                take = name not in defines and outer_cond_true(stack)
                stack.append((take, take))
                continue
            if stripped.startswith("#else"):
                cond, _ = stack.pop()
                emit = (not cond) and outer_cond_true(stack)
                stack.append((cond, emit))
                continue
            if stripped.startswith("#endif"):
                stack.pop()
                continue
            if all(emit for _, emit in stack):
                out.append(line)

    with open(dst, "w") as f:
        f.writelines(out)


if __name__ == "__main__":
    main()
