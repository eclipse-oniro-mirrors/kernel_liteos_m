#!/usr/bin/env python3
"""
Linux-style asm-offsets generator for the BOX feature (shared by all targets).

Compiles los_offsets.c to assembly with the same include set the kernel build
uses, then converts the emitted @@BOX_OFFSET@@ lines into a C header of
#defines for the ported asm to include.

Two architectures are supported, selected by --arch:
  arm     (default) arm-none-eabi-gcc -mcpu=cortex-m4 -mthumb,
          arch/arm/cortex_m/box/los_offsets.c
  risc-v  <board_toolchain_path>/clang --target=riscv32 ... (--cc/--cc-flags,
          see targets/hispark_hiditing/liteos_m/box/offsets/BUILD.gn),
          arch/risc-v/box/los_offsets.c

Wired into the build as a GN action (targets/<t>/liteos_m/box/offsets/BUILD.gn):
runs on every build and regenerates box/kernel/los_offsets.h whenever a
struct-defining input changes. The write is compare-and-swap - identical
content leaves the header (and its mtime) untouched, so an unchanged struct
costs nothing. Because this build has no depfiles, the --touch list (the
consumer sources) is mtime-bumped only on real changes: that bump is what
drives their recompilation, and a header change on its own would leave the
stale objects in place.

This file lives in kernel/liteos_m/tools so every target shares one copy:
the target-specific pieces are --target-dir (targets/<name>, board include
paths) and, for risc-v, the compiler.

Usage (manual form, equivalent to the action):
  gen_offsets.py --kernel-dir <kernel/liteos_m> --out-dir <hb product out>
                 --target-dir <targets/ht6553> --arch arm
                 --source <los_offsets.c> --output <los_offsets.h>
                 [--cc <compiler>] [--cc-flags "<flags>"]
                 [--stamp <ninja output>] [--touch <consumer source>]...
"""
import argparse
import os
import re
import shlex
import subprocess
import sys

# Marker line in the compiler's -S output. The inline asm emits the marker
# inside a C comment on clang (its integrated assembler validates inline asm
# even with -S and rejects a bare "@@..." statement) and clang prints that
# comment back as "# @@BOX_OFFSET@@ sym value"; gcc (ARM boards) emits the
# bare "@@BOX_OFFSET@@ sym value". Accept all three spellings.
MARKER = re.compile(r'^\s*(?:#\s*)?(?:/\*\s*)?@@BOX_OFFSET@@\s+(\S+)\s+[$#]?(\S+?)(?:\s*\*/)?\s*$')

# Include sets mirrored from the kernel compile command - a hand-maintained
# copy, because this script runs its own compiler pass outside gn and so sees
# none of the module include_dirs. Any header directory the kernel gains has
# to be added here too, or los_offsets.c fails to resolve its includes.
# Refresh via:
#   ninja -t commands obj/kernel/liteos_m/kernel/base/base.los_task.o | head -1
KERNEL_REL_INCS = {
    "arm": [
        "kernel/base/include",
        "kernel/include",
        "kernel/box/include",
        "kernel/extended/include",
        "arch/arm/common",
        "arch/arm/cortex_m",
        "arch/arm/cortex_m/box",
        "arch/arm/include",
        "arch/include",
        "compat/cmsis",
    ],
    "risc-v": [
        "kernel/base/include",
        "kernel/include",
        "kernel/box/include",
        "kernel/extended/include",
        "arch/risc-v/common",
        "arch/risc-v",
        "arch/risc-v/include",
        "arch/risc-v/include/arch",
        "arch/risc-v/box",
        "arch/include",
    ],
}

# Compiler + language flags per architecture (overridable with --cc/--cc-flags).
ARCH_CC = {
    "arm": "arm-none-eabi-gcc",
    "risc-v": "clang",
}
ARCH_CC_FLAGS = {
    "arm": ["-mcpu=cortex-m4", "-mthumb", "-std=c99"],
    "risc-v": ["--target=riscv32", "-march=rv32imfdc", "-mabi=ilp32d", "-std=gnu99", "-w"],
}

# Board include dirs, relative to --target-dir (a missing one is a harmless -I).
TARGET_REL_INCS = [
    "liteos_m/board",
    "liteos_m/board/include",
    "liteos_m/board/include/asm",
    "liteos_m/board/driver",
]

LITEOS_REL_INCS = [
    "commonlibrary/utils_lite/include",
    "third_party/cmsis/CMSIS/Core/Include",
    "third_party/cmsis/CMSIS/RTOS2/Include",
    "third_party/musl/porting/liteos_m/kernel/include",
    "third_party/bounds_checking_function/include",
]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--kernel-dir", required=True, help="kernel/liteos_m root")
    ap.add_argument("--out-dir", required=True, help="hb product out dir (holds config.h)")
    ap.add_argument("--target-dir", required=True,
                    help="target root, e.g. targets/ht6553 (board include dirs base)")
    ap.add_argument("--arch", default="arm", choices=sorted(KERNEL_REL_INCS),
                    help="architecture include set + default compiler")
    ap.add_argument("--cc", default=None,
                    help="compiler executable (default: per-arch, e.g. arm-none-eabi-gcc)")
    ap.add_argument("--cc-flags", default=None,
                    help="compiler language/target flags, shell-split (default: per-arch; "
                         "pass the board's board_cflags so struct layout matches the kernel)")
    ap.add_argument("--source", required=True)
    ap.add_argument("--output", required=True)
    ap.add_argument("--stamp", default=None,
                    help="ninja-declared output file; created/touched only on real changes")
    ap.add_argument("--touch", action="append", default=[],
                    help="consumer source to mtime-bump on real changes (repeatable)")
    a = ap.parse_args()

    liteos_root = os.path.abspath(os.path.join(a.kernel_dir, "..", ".."))
    incs = []
    for p in KERNEL_REL_INCS[a.arch]:
        incs += ["-I", os.path.join(a.kernel_dir, p)]
    for p in TARGET_REL_INCS:
        incs += ["-I", os.path.join(a.kernel_dir, a.target_dir, p)]
    for p in LITEOS_REL_INCS:
        incs += ["-I", os.path.join(liteos_root, p)]

    cc = a.cc or ARCH_CC[a.arch]
    cc_flags = shlex.split(a.cc_flags) if a.cc_flags is not None else ARCH_CC_FLAGS[a.arch]

    asm_file = a.output + ".s"
    # The header is generated into the source tree (targets/<t>/liteos_m/box/kernel),
    # which does not exist until the first BOX build.
    out_dir = os.path.dirname(a.output)
    if out_dir and not os.path.isdir(out_dir):
        os.makedirs(out_dir)
    cmd = ([cc, "-S",
            "-D__LITEOS__", "-D__LITEOS_M__", "-D_XOPEN_SOURCE=700", "-DOHOS_DEBUG",
            "-DGEN_OFFSETS",
            "-imacros", os.path.join(a.out_dir, "config.h")]
           + cc_flags + incs + ["-o", asm_file, a.source])
    subprocess.check_call(cmd)

    defines = {}
    with open(asm_file) as f:
        for line in f:
            m = MARKER.match(line.strip())
            if m:
                defines[m.group(1)] = m.group(2)
    os.unlink(asm_file)

    if not defines:
        sys.exit("error: no @@BOX_OFFSET@@ lines found - check compile flags "
                 "(is LOSCFG_BOX enabled in --out-dir/config.h?)")

    content = ("/* GENERATED by gen_offsets.py - do not edit. */\n"
               "#ifndef _LOS_BOX_OFFSETS_H\n#define _LOS_BOX_OFFSETS_H\n\n")
    # #ifndef per define: arch/risc-v/include/arch/cpu.h already hardcodes
    # TASK_CB_KERNEL_SP / TASK_CB_STATUS for the non-BOX dispatcher and the
    # build treats macro redefinition as an error. los_offsets.c's
    # _Static_asserts still pin those pre-existing constants to the structs.
    for k in sorted(defines):
        content += "#ifndef %s\n#define %s %s\n#endif\n" % (k, k, defines[k])
    content += "\n#endif /* _LOS_BOX_OFFSETS_H */\n"

    for k in sorted(defines):
        print("  %-28s %s" % (k, defines[k]))

    changed = True
    if os.path.exists(a.output):
        with open(a.output) as f:
            changed = (f.read() != content)
    stamp_missing = a.stamp and not os.path.exists(a.stamp)

    if not changed and not stamp_missing:
        print("gen_offsets: %s unchanged - no write, no touch" % a.output)
        return

    if changed:
        with open(a.output, "w") as f:
            f.write(content)
        for t in a.touch:
            os.utime(t, None)
        print("gen_offsets: wrote %s (%d offsets), touched %d consumer(s)"
              % (a.output, len(defines), len(a.touch)))
        print("gen_offsets: *** OFFSETS CHANGED - run the build AGAIN (or")
        print("gen_offsets: *** rm -rf out/.../obj) before flashing! The")
        print("gen_offsets: *** same-build recompile is NOT reliable: this")
        print("gen_offsets: *** build system has no depfiles, and ninja's")
        print("gen_offsets: *** initial mtime scan happens before this")
        print("gen_offsets: *** action runs.")
    else:
        print("gen_offsets: header unchanged (stamp first run)")
    if a.stamp:
        with open(a.stamp, "a"):
            pass
        os.utime(a.stamp, None)


if __name__ == "__main__":
    main()
