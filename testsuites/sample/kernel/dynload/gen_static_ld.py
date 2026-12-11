#!/usr/bin/env python3
# Copyright (c) 2026-2026 Huawei Device Co., Ltd. All rights reserved.
#
# Redistribution and use in source and in binary forms, with or without modification,
# are permitted provided that the following conditions are met:
#
# 1. Redistributions of source code must retain the above copyright notice, this list of
#    conditions and the following disclaimer.
#
# 2. Redistributions in binary form must reproduce the above copyright notice, this list
#    of conditions and the following disclaimer in the documentation and/or other materials
#    provided with the distribution.
#
# 3. Neither the name of the copyright holder nor the names of its contributors may be used
#    to endorse or promote products derived from this software without specific prior written
#    permission.
#
# THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
# "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
# THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
# PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR
# CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
# EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
# PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
# OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
# WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
# OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
# ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
"""gen_static_ld.py - build the STATIC-load payloads (.c -> .so -> BYTE dump .ld),
wrap them with __<stem>_so / __<stem>_so_end boundaries into mem_load_so.ld, and
inject an INCLUDE block for it into the board link script (idempotent).
"""

import argparse
import os
import shlex
import subprocess
import sys

# STATIC payload recipes: so output -> sources; one .c builds into one .so.
SO_RULES = [
    ("dynld_static.so", ["dynld_static.c"]),
]

# 512-byte pages: the ALL-mode loader places the data segment at regionStart +
# align(codeSize, p_align), and ArchDlRegionAlign needs that start pow2-aligned;
SO_FLAGS = ["-fPIC", "-shared", "-nostdlib", "-nostartfiles", "-z", "max-page-size=256"]

BOARD_LD_IN = "targets/stm32f407vet6/liteos_m/board/liteos.ld.in"
INJECT_ANCHOR = "__common_rodata_start = .;"


def run(cc_cmd, flags, cwd, what):
    cmd = cc_cmd + flags
    if subprocess.run(cmd, cwd=cwd).returncode != 0:
        print("failed to build %s: %s" % (what, " ".join(cmd)), file=sys.stderr)
        return False
    return True


def symbol_name(so_name):
    stem = so_name[:-len(".so")] if so_name.endswith(".so") else so_name
    return "__%s_so" % stem


def inject_board_ld(ld_path, mem_ld):
    """Insert the __mem_load_start / INCLUDE / __mem_load_end block before the
    anchor line, matching the anchor's indentation; skip when already present."""
    with open(ld_path, "r") as f:
        lines = f.readlines()
    if any("mem_load_so.ld" in line for line in lines):
        print("%s already includes mem_load_so.ld" % ld_path)
        return
    try:
        anchor = next(i for i, line in enumerate(lines) if INJECT_ANCHOR in line)
    except StopIteration:
        sys.exit("anchor %r not found in %s" % (INJECT_ANCHOR, ld_path))
    indent = lines[anchor][:len(lines[anchor]) - len(lines[anchor].lstrip())]
    block = ["%s__mem_load_start = .;\n" % indent,
             "%sINCLUDE %s\n" % (indent, mem_ld),
             "%s__mem_load_end = .;\n" % indent]
    lines[anchor:anchor] = block
    with open(ld_path, "w") as f:
        f.writelines(lines)
    print("injected mem_load_so.ld INCLUDE into %s" % ld_path)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cc", required=True, help="cross compiler command")
    parser.add_argument("--src-dir", required=True, help="payload .c sources dir")
    parser.add_argument("--out-dir", required=True,
                        help="output dir for the .so, per-so .ld and mem_load_so.ld")
    parser.add_argument("--arch-flags", default="", help="target arch flags")
    args = parser.parse_args()

    cc_cmd = shlex.split(args.cc)
    if not cc_cmd:
        sys.exit("invalid --cc command: %r" % args.cc)
    src_dir = os.path.abspath(args.src_dir)
    out_dir = os.path.abspath(args.out_dir)
    arch_flags = shlex.split(args.arch_flags)

    for _, inputs in SO_RULES:
        for src in inputs:
            if not os.path.isfile(os.path.join(src_dir, src)):
                sys.exit("source not found: %s" % os.path.join(src_dir, src))
    os.makedirs(out_dir, exist_ok=True)

    # Stage 1: one .c -> one .so.
    for output, inputs in SO_RULES:
        cc_inputs = [os.path.join(src_dir, src) for src in inputs]
        if not run(cc_cmd, SO_FLAGS + arch_flags + cc_inputs + ["-o", output],
                   out_dir, output):
            return 1

    # Stage 2: so -> BYTE(0x..) dump, then the boundary-symbol wrapper.
    wrapper = []
    for output, _ in SO_RULES:
        with open(os.path.join(out_dir, output), "rb") as f:
            dump = "".join("BYTE(0x%02X)\n" % byte for byte in f.read())
        ld_name = output[:-len(".so")] + ".ld"
        ld_path = os.path.join(out_dir, ld_name)
        with open(ld_path, "w") as f:
            f.write(dump)
        sym = symbol_name(output)
        wrapper += ["%s = .;\n" % sym, "INCLUDE %s\n" % ld_path,
                    "%s_end = .;\n" % sym, "\n"]
    mem_ld = os.path.join(out_dir, "mem_load_so.ld")
    with open(mem_ld, "w") as f:
        f.writelines(wrapper)

    # Stage 3: inject the INCLUDE into the board link script (absolute path:
    # ld resolves INCLUDE against its CWD, not the -T script's directory).
    board_ld = os.path.join(os.path.dirname(os.path.abspath(__file__)),
                            "..", "..", "..", "..", BOARD_LD_IN)
    inject_board_ld(os.path.normpath(board_ld), mem_ld)
    print("generated %s (%d so images)" % (mem_ld, len(SO_RULES)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
