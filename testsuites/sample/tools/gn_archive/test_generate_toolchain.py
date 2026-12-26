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

"""Tests for generate_toolchain.py."""

import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
from archive_test_helpers import ARCHIVE_DIR, load_archive_module

MODULE = ARCHIVE_DIR / "generate_toolchain.py"


class GenerateToolchainTest(unittest.TestCase):
    def setUp(self):
        self._tmp = tempfile.TemporaryDirectory()
        self.root = Path(self._tmp.name)
        self.output = self.root / "profile.json"

    def tearDown(self):
        self._tmp.cleanup()

    def run_generator(self, *extra):
        return subprocess.run(
            [sys.executable, str(MODULE), "--output", str(self.output),
             "--cc", "/usr/bin/cc", "--asm", "/usr/bin/cc", "--ar", "/usr/bin/ar",
             *extra],
            capture_output=True, text=True)

    def test_minimal_profile(self):
        result = self.run_generator("--includes=/a;/b", "--defines=FOO;BAR=1",
                                    "--flags=-O2", "--c-flags=-std=c99",
                                    "--kernel-flags=-include/hdr.h")
        self.assertEqual(result.returncode, 0, result.stderr)
        profile = json.loads(self.output.read_text())
        self.assertEqual(profile["cc"][0], "/usr/bin/cc")
        self.assertIn("-I/a", profile["cc"])
        self.assertIn("-DBAR=1", profile["cc"])
        self.assertIn("-std=c99", profile["cc"])
        self.assertIn("-include/hdr.h", profile["cc"])
        self.assertNotIn("-std=c99", profile["asm"])
        self.assertEqual(profile["ar"], "/usr/bin/ar")

    def test_musl_commands(self):
        result = self.run_generator("--musl", "--musl-includes=/musl",
                                    "--musl-flags=-Wno-error")
        self.assertEqual(result.returncode, 0, result.stderr)
        profile = json.loads(self.output.read_text())
        self.assertEqual(profile["musl_cc"][0], "/usr/bin/cc")
        self.assertIn("-I/musl", profile["musl_cc"])
        self.assertIn("-Wno-error", profile["musl_cc"])
        self.assertNotIn("-Wno-error", profile["cc"])

    def test_musl_options_require_musl(self):
        result = self.run_generator("--musl-includes=/musl")
        self.assertNotEqual(result.returncode, 0)

    def test_effective_abi_uses_last_driver_option(self):
        result = self.run_generator("--musl", "--flags=-march=rv32imafc;-mabi=ilp32f;"
                                    "SHELL:-target riscv32-unknown-elf;-march=rv32gc;-mabi=ilp32d")
        self.assertEqual(result.returncode, 0, result.stderr)
        module = load_archive_module("generate_toolchain")
        profile = json.loads(self.output.read_text())
        module.validate_profile(profile, musl=True, product_flags={
            "board": ["--target=riscv32-unknown-elf", "-march=rv32gc"],
            "link": ["-mabi=ilp32f", "-mabi=ilp32d"]})

    def test_inconsistent_compiler_options(self):
        module = load_archive_module("generate_toolchain")
        for option, value, other in (("-mabi", "ilp32d", "ilp32f"),
                                     ("-mcpu", "sifive-e31", "sifive-e34")):
            for kind in ("asm", "musl_cc", "musl_asm"):
                with self.subTest(option=option, kind=kind):
                    profile = {k: ["/usr/bin/cc", "-march=rv32gc", "-mabi=ilp32d"]
                               for k in module.COMMANDS + module.MUSL_COMMANDS}
                    profile["ar"] = "/usr/bin/ar"
                    if option == "-mcpu":
                        for command in (profile[k] for k in module.COMMANDS + module.MUSL_COMMANDS):
                            command.append(f"{option}={value}")
                    profile[kind].pop()
                    with self.assertRaisesRegex(ValueError, f"{kind}: missing {option}"):
                        module.validate_profile(profile, musl=True)
                    profile[kind].append(f"{option}={other}")
                    with self.assertRaisesRegex(ValueError, f"{kind}: {option}={other} conflicts"):
                        module.validate_profile(profile, musl=True)

    def test_invalid_rv32_options(self):
        module = load_archive_module("generate_toolchain")
        for flags in (["--target=riscv64"], ["-target", "arm-none-eabi"], ["-march=rv64gc"],
                      ["-mabi=lp64"], ["-march=rv32imafcxvendor_d", "-mabi=ilp32d"],
                      ["-march=rv32imc_zifencei", "-mabi=ilp32f"], ["-march=rv32e", "-mabi=ilp32"],
                      ["-march="], ["--target"]):
            with self.subTest(flags=flags), self.assertRaises(ValueError):
                module.abi_options("cc", flags)

    def test_tool_path_checks_at_build_time(self):
        module = load_archive_module("generate_toolchain")
        profile = {"cc": ["/usr/bin/cc"], "asm": ["/usr/bin/cc"], "ar": "/usr/bin/ar"}
        with self.assertRaisesRegex(ValueError, "differs from product tool"):
            module.validate_profile(profile, product_tools={"asm": "/usr/bin/ar"})
        profile["ar"] = str(self.root / "missing")
        with self.assertRaisesRegex(ValueError, "ar: tool is missing"):
            module.validate_profile(profile, check_tools=True)

    def test_musl_adds_both_command_pairs(self):
        result = self.run_generator("--musl")
        self.assertEqual(result.returncode, 0, result.stderr)
        written = json.loads(self.output.read_text())
        self.assertIn("musl_cc", written)
        self.assertIn("musl_asm", written)

    def test_profile_without_musl_commands_is_rejected(self):
        module = load_archive_module("generate_toolchain")
        with self.assertRaises(ValueError):
            module.validate_profile({
                "cc": ["/usr/bin/cc"],
                "asm": ["/usr/bin/cc"],
                "ar": "/usr/bin/ar",
            }, musl=True)

    def test_profile_with_bad_file_id_is_rejected(self):
        module = load_archive_module("generate_toolchain")
        with self.assertRaises(ValueError):
            module.validate_profile({
                "cc": ["/usr/bin/cc"],
                "asm": ["/usr/bin/cc"],
                "ar": "/usr/bin/ar",
                "file_id_define": "not-an-identifier",
            })

    def test_file_id_define(self):
        result = self.run_generator("--file-id-define=THIS_FILE_ID")
        self.assertEqual(result.returncode, 0, result.stderr)
        profile = json.loads(self.output.read_text())
        self.assertEqual(profile["file_id_define"], "THIS_FILE_ID")

    def test_invalid_file_id_define(self):
        result = self.run_generator("--file-id-define=not-an-identifier")
        self.assertNotEqual(result.returncode, 0)

    def test_relative_compiler_is_rejected(self):
        result = subprocess.run(
            [sys.executable, str(MODULE), "--output", str(self.output),
             "--cc", "cc", "--asm", "/usr/bin/cc", "--ar", "/usr/bin/ar"],
            capture_output=True, text=True)
        self.assertNotEqual(result.returncode, 0)


if __name__ == "__main__":
    unittest.main()
