#!/usr/bin/env python3
# Copyright (c) 2026-2026 Huawei Device Co., Ltd. All rights reserved.
#
# Redistribution and use in source and binary forms, with or without modification,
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

"""Generate the toolchain JSON consumed by the lightweight GN archive."""

import argparse
import json
import os
from pathlib import Path
import re
import shlex

_IDENTIFIER = re.compile(r"[A-Za-z_][A-Za-z0-9_]*")

# Compiler commands of a toolchain profile: one for C sources and one for
# assembly sources. Sources under musl or lib/posix use the "musl_" companions.
COMMANDS = ("cc", "asm")
MUSL_COMMANDS = ("musl_cc", "musl_asm")
ASSEMBLY_COMMANDS = ("asm", "musl_asm")


def abi_options(kind, flags):
    """Read explicit driver options in command order. Later options override earlier ones."""
    options = {}
    args = iter(flags)
    for arg in args:
        key, sep, value = arg.partition("=")
        if key == "-target":
            key = "--target"
        if key not in ("--target", "-march", "-mabi", "-mcpu"):
            continue
        if not sep:
            value = next(args, "")
        if not value or value.startswith("-"):
            raise ValueError(f"{kind}: missing value for {key}")
        options[key] = value
    target = options.get("--target")
    arch = options.get("-march")
    abi = options.get("-mabi")
    if target and target.split("-")[0] != "riscv32":
        raise ValueError(f"{kind}: expected an RV32 target, got {target}")
    if arch and not arch.startswith(("rv32i", "rv32e", "rv32g")):
        raise ValueError(f"{kind}: expected an RV32 ISA, got {arch}")
    if abi and abi not in ("ilp32", "ilp32e", "ilp32f", "ilp32d"):
        raise ValueError(f"{kind}: unsupported RV32 ABI {abi}")
    if arch and abi:
        # Do not count letters in vendor (x...), supervisor or Z extensions.
        base = re.split("[xsz]", arch[4:], maxsplit=1)[0]
        if (abi == "ilp32e") != base.startswith("e"):
            raise ValueError(f"{kind}: -mabi={abi} is incompatible with -march={arch}")
        if abi in ("ilp32f", "ilp32d") and "g" not in base and abi[-1] not in base:
            raise ValueError(f"{kind}: -mabi={abi} requires {abi[-1].upper()} in -march={arch}")
    return options


def _invalid_command(command):
    """Tell whether a command is not an argument array starting with an absolute path."""
    return (not isinstance(command, list) or not command
            or not all(isinstance(arg, str) for arg in command)
            or not Path(command[0]).is_absolute())


def _validate_command_arrays(profile, commands):
    """Check every command that is required or present in the profile."""
    for kind in COMMANDS + MUSL_COMMANDS:
        if kind not in commands and kind not in profile:
            continue
        if _invalid_command(profile.get(kind)):
            raise ValueError(f"{kind} requires an argument array starting with an absolute compiler path")


def _validate_scalar_entries(profile):
    """Check the archiver path and the optional file identifier, and return the path."""
    ar = profile.get("ar")
    if not isinstance(ar, str) or not Path(ar).is_absolute():
        raise ValueError("ar requires an absolute archiver path")
    file_id = profile.get("file_id_define")
    if file_id is not None and (not isinstance(file_id, str)
                                or not _IDENTIFIER.fullmatch(file_id)):
        raise ValueError("file_id_define must be a C identifier")
    return ar


def _check_tools(profile, commands, ar, product_tools, check_tools):
    """Compare the tools with the product's and check that they can be run."""
    tools = {kind: profile[kind][0] for kind in commands}
    tools["ar"] = ar
    for kind, path in tools.items():
        if check_tools and not (Path(path).is_file() and os.access(path, os.X_OK)):
            raise ValueError(f"{kind}: tool is missing or not executable: {path}")
        expected = (product_tools or {}).get(kind.replace("musl_", ""))
        if expected and Path(path).resolve() != Path(expected).resolve():
            raise ValueError(f"{kind}: {path} differs from product tool {expected}")


def _collect_abi_options(profile, commands, product_flags):
    """Collect the ISA and ABI options of every command, product flags included."""
    options = {kind: abi_options(kind, profile[kind][1:]) for kind in commands}
    for kind, flags in (product_flags or {}).items():
        options[kind] = abi_options(kind, flags)
    return options


def _check_consistent_options(options):
    """Require commands that specify one option to agree, and return the reference."""
    reference = {}
    for kind, values in options.items():
        for key, value in values.items():
            owner, expected = reference.setdefault(key, (kind, value))
            if expected != value:
                raise ValueError(f"{kind}: {key}={value} conflicts with {owner} {key}={expected}")
    return reference


def _check_explicit_options(options, reference, commands):
    """Require an explicitly specified ISA, ABI or CPU option in every command."""
    # Profiles using only compiler defaults remain valid. If the ISA, ABI or
    # CPU is specified, every archive command must explicitly agree on that option.
    for key in ("-march", "-mabi", "-mcpu"):
        if key in reference:
            for kind in commands:
                if key not in options[kind]:
                    raise ValueError(f"{kind}: missing {key} specified by {reference[key][0]}")


def validate_profile(profile, *, musl=False, product_flags=None, product_tools=None, check_tools=False):
    """Validate a profile, optionally against the product's compiler and link inputs."""
    if not isinstance(profile, dict):
        raise ValueError("Toolchain profile must be a JSON object")
    commands = COMMANDS + MUSL_COMMANDS if musl else COMMANDS
    _validate_command_arrays(profile, commands)
    ar = _validate_scalar_entries(profile)
    _check_tools(profile, commands, ar, product_tools, check_tools)
    options = _collect_abi_options(profile, commands, product_flags)
    _check_explicit_options(options, _check_consistent_options(options), commands)


def cmake_list(value):
    """Split a CMake-style semicolon list and drop empty items."""
    return [item for item in value.split(";") if item]


def common_flags(items):
    """Expand SHELL: items with shell quoting and keep the other items unchanged."""
    flags = []
    for item in items:
        if item.startswith("SHELL:"):
            flags.extend(shlex.split(item[len("SHELL:"):]))
        else:
            flags.append(item)
    return flags


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", required=True, type=Path)
    for tool in ("cc", "asm", "ar"):
        parser.add_argument(f"--{tool}", required=True, help="Absolute tool path")
    parser.add_argument("--includes", type=cmake_list, default=[], help="Include directories as a CMake list")
    parser.add_argument("--defines", type=cmake_list, default=[], help="Defines as a CMake list")
    parser.add_argument("--flags", type=cmake_list, default=[], help="Common flags as a CMake list")
    parser.add_argument("--c-flags", type=cmake_list, default=[], help="C-only flags as a CMake list")
    parser.add_argument("--kernel-flags", type=cmake_list, default=[], help="Kernel-only flags as a CMake list")
    parser.add_argument("--musl", action="store_true", help="Include musl and POSIX compiler commands")
    parser.add_argument("--musl-includes", type=cmake_list, default=[], help="Musl private directories as a CMake list")
    parser.add_argument("--musl-flags", type=cmake_list, default=[], help="Musl-only flags as a CMake list")
    parser.add_argument("--file-id-define", metavar="NAME",
                        help="Add -DNAME=<source file ID> to every compile")
    args = parser.parse_args()
    if not args.musl and (args.musl_includes or args.musl_flags):
        parser.error("--musl-includes and --musl-flags require --musl")
    if args.file_id_define and not _IDENTIFIER.fullmatch(args.file_id_define):
        parser.error("--file-id-define expects a C identifier")

    try:
        includes = ["-I" + path for path in args.includes]
        common = ["-D" + define for define in args.defines] + common_flags(args.flags)
        c_flags = common_flags(args.c_flags)
        kernel_flags = common_flags(args.kernel_flags)
        profile = {
            "cc": [args.cc, *includes, *c_flags, *common, *kernel_flags],
            "asm": [args.asm, *includes, *common, *kernel_flags],
        }
        if args.musl:
            musl_includes = ["-I" + path for path in args.musl_includes]
            musl_flags = common_flags(args.musl_flags)
            profile["musl_cc"] = [args.cc, *musl_includes, *includes, *c_flags, *common, *musl_flags]
            profile["musl_asm"] = [args.asm, *musl_includes, *includes, *common, *musl_flags]
        profile["ar"] = args.ar
        if args.file_id_define:
            profile["file_id_define"] = args.file_id_define
        validate_profile(profile, musl=args.musl)
        args.output.parent.mkdir(parents=True, exist_ok=True)
        text = json.dumps(profile, indent=2) + "\n"
        if not args.output.exists() or args.output.read_text() != text:
            args.output.write_text(text)
    except (ValueError, OSError) as exc:
        parser.error(str(exc))


if __name__ == "__main__":
    main()
