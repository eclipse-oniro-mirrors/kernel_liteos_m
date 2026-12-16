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

"""Generate lightweight GN and compiler configuration from an effective .config."""

import argparse
import json
from pathlib import Path
import re

from generate_toolchain import COMMANDS, MUSL_COMMANDS, validate_profile

_NAME = re.compile(r"LOSCFG_[A-Za-z0-9_]+")
_INTEGER = re.compile(r"-?(?:0|[1-9][0-9]*|0[xX][a-fA-F0-9]+)")
_STRING = re.compile(r'"[^"\\$\x00-\x1f]*"')
_KCONFIG = re.compile(r"(?:menu)?config\s+([A-Za-z0-9_]+)")
_TYPE = re.compile(r"(?:def_)?(bool|tristate|int|hex|string)\b")


_SECTION_KEYWORDS = ("menu", "choice", "endchoice", "endmenu", "comment", "if", "endif")


def _add_declared_type(line, types):
    """Record the type that a line declares for the current Kconfig symbol."""
    kind = _TYPE.match(line)
    if kind:
        types.add(kind[1])


def _classify_line(line, indent, symbols, current):
    """Return the symbol being declared and the indent of a help block that starts."""
    declaration = _KCONFIG.fullmatch(line)
    if declaration:
        return symbols.setdefault(declaration[1], set()), None
    if line in ("help", "---help---"):
        return current, indent
    if line.split()[0] in _SECTION_KEYWORDS:
        return None, None
    if current is not None:
        _add_declared_type(line, current)
    return current, None


def _collect_file_symbols(path, symbols):
    """Add the types declared by one Kconfig file to symbols."""
    current = None
    help_indent = None
    for raw in path.read_text(errors="ignore").expandtabs().splitlines():
        indent = len(raw) - len(raw.lstrip())
        line = raw.partition("#")[0].strip()
        if not line:
            continue
        if help_indent is not None:
            if indent > help_indent:
                continue
            help_indent = None
        current, help_indent = _classify_line(line, indent, symbols, current)


def collect_kconfig_symbols(kconfig_root):
    """Collect declared types, including symbols declared in multiple files."""
    root = Path(kconfig_root)
    if not root.is_dir():
        raise ValueError(f"Kconfig root does not exist: {root}")
    symbols = {}
    for path in sorted(root.rglob("Kconfig*")):
        if path.is_file():
            _collect_file_symbols(path, symbols)
    return symbols


def _is_undeclared(name, value, symbols, allowed):
    """Tell whether an enabled symbol is missing from Kconfig and not allowed."""
    return (name[len("LOSCFG_"):] not in symbols and value != "n"
            and name not in allowed)


def _declared_type(config, lineno, name, symbols):
    """Return the Kconfig type of a symbol, or None when Kconfig does not declare it."""
    types = symbols.get(name[len("LOSCFG_"):])
    if types is None:
        return None
    if len(types) != 1:
        raise ValueError(f"{config}:{lineno}: missing or conflicting Kconfig type for {name}")
    return next(iter(types))


def _convert_value(config, lineno, name, value, kind):
    """Return the GN and C values of an option, or None when it is disabled."""
    # GN gates use defined(), so a disabled boolean must be absent.
    if kind in ("bool", "tristate"):
        if value in ("n", "0"):
            return None
        if value not in ("y", "1"):
            raise ValueError(f"{config}:{lineno}: {name} expects y/n or 1/0, got {value!r}")
        return "true", "1"
    if kind is None:
        if value == "n":
            return None
        if value == "y":
            return "true", "1"
    if kind in (None, "int", "hex") and _INTEGER.fullmatch(value):
        if kind == "hex" and value.startswith("-"):
            raise ValueError(f"{config}:{lineno}: {name} expects an unsigned hex value")
        return str(int(value, 0)), value
    if kind in (None, "string") and _STRING.fullmatch(value):
        return value, value
    raise ValueError(f"{config}:{lineno}: {name} has unsupported {kind or 'config'} value {value!r}")


def parse_entries(config, symbols=None, allow_unknown=()):
    """Validate effective values before generating either GN or C definitions."""
    allowed = {item if item.startswith("LOSCFG_") else "LOSCFG_" + item
               for item in allow_unknown}
    unknown = []
    entries = []
    seen = set()
    for lineno, line in enumerate(config.read_text().splitlines(), 1):
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        name, _, value = line.partition("=")
        if not _NAME.fullmatch(name):
            raise ValueError(f"{config}:{lineno}: invalid option {line!r}")
        if name in seen:
            raise ValueError(f"{config}:{lineno}: repeated option {line!r}")
        seen.add(name)
        kind = None
        if symbols is not None:
            if _is_undeclared(name, value, symbols, allowed):
                unknown.append(name)
                continue
            kind = _declared_type(config, lineno, name, symbols)
        converted = _convert_value(config, lineno, name, value, kind)
        if converted is not None:
            entries.append((name, *converted))
    if unknown:
        raise ValueError(
            f"{config}: symbols not defined by Kconfig: {', '.join(unknown)}; "
            "remove them or pass --allow-unknown-symbol")
    return entries


def generate(config, output, board_header, toolchain=None, kconfig_root=None,
             allow_unknown=()):
    """Write effective.gni and the configuration headers from a .config.

    The toolchain profile, when given, is rewritten as toolchain.json with the
    configuration include paths. Symbols are validated against Kconfig unless
    kconfig_root is None.
    """
    config = Path(config)
    output = Path(output)
    symbols = collect_kconfig_symbols(kconfig_root) if kconfig_root is not None else None
    entries = parse_entries(config, symbols, allow_unknown)

    def write(name, content):
        path = output / name
        if not path.exists() or path.read_text() != content:
            path.write_text(content)

    output.mkdir(parents=True, exist_ok=True)
    write("effective.gni", "".join(f"{name} = {gn_value}\n"
                                   for name, gn_value, _ in entries))
    write("liteos_asm_config.h", "#ifndef LITEOS_ASM_CONFIG_H\n#define LITEOS_ASM_CONFIG_H\n"
          + "".join(f"#define {name} {c_value}\n" for name, _, c_value in entries)
          + "#endif\n")
    if board_header:
        board_header = Path(board_header)
        if not board_header.is_file():
            raise ValueError(f"Missing board header: {board_header}")
        # json.dumps() supplies the quoting of a C string literal.
        board_include = f"#include {json.dumps(str(board_header.resolve()))}\n"
    else:
        board_include = ""
    write("target_config.h", '#ifndef LITEOS_M_PRODUCT_CONFIG_H\n'
          '#define LITEOS_M_PRODUCT_CONFIG_H\n#include "liteos_asm_config.h"\n'
          + board_include + "#endif\n")
    if toolchain:
        profile = json.loads(Path(toolchain).read_text())
        validate_profile(profile, musl=any(name == "LOSCFG_LIBC_MUSL" for name, _, _ in entries))
        # Every command force-includes the configuration header. Assembly
        # sources never include los_config.h, and a C source may include a
        # header with configuration-dependent declarations before it includes
        # los_config.h.
        config_flags = [f"-I{output.resolve()}",
                        f"-include{output.resolve() / 'liteos_asm_config.h'}"]
        for kind in COMMANDS + MUSL_COMMANDS:
            if kind not in profile:
                continue
            compiler, *flags = profile[kind]
            profile[kind] = [compiler, *config_flags, *flags]
        write("toolchain.json", json.dumps(profile, indent=2) + "\n")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--config", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--board-header", type=Path)
    parser.add_argument("--toolchain", type=Path)
    # This file lives in <kernel>/build/gn/archive/, three levels below the root.
    parser.add_argument("--kconfig-root", type=Path,
                        default=Path(__file__).resolve().parents[3],
                        help="Kconfig tree used to validate symbols (default: kernel root)")
    parser.add_argument("--allow-unknown-symbol", action="append", default=[],
                        metavar="LOSCFG_NAME",
                        help="Accept a symbol that the Kconfig tree does not declare")
    args = parser.parse_args()
    try:
        generate(args.config, args.output, args.board_header, args.toolchain,
                 kconfig_root=args.kconfig_root,
                 allow_unknown=args.allow_unknown_symbol)
    except (ValueError, OSError) as exc:
        parser.error(str(exc))


if __name__ == "__main__":
    main()
