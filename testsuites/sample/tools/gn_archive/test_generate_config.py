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

"""Tests for generate_config.py."""

import json
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
from archive_test_helpers import load_archive_module


class GenerateConfigTest(unittest.TestCase):
    def setUp(self):
        self.generate_config = load_archive_module("generate_config")
        self._tmp = tempfile.TemporaryDirectory()
        self.root = Path(self._tmp.name)
        (self.root / "Kconfig").write_text(
            "config KNOWN\n    bool\nmenuconfig ALSO\n    bool\n"
            "config COUNT\n    int\nconfig NAME\n    string\n")
        self.output = self.root / "out"

    def tearDown(self):
        self._tmp.cleanup()

    def write_config(self, text, name="product.config"):
        path = self.root / name
        path.write_text(text)
        return path

    def test_values_and_disabled_entries(self):
        config = self.write_config(
            "LOSCFG_KNOWN=y\n"
            "LOSCFG_ALSO=n\n"
            "LOSCFG_COUNT=0x10\n"
            "LOSCFG_NAME=\"value\"\n")
        self.generate_config.generate(config, self.output, None,
                                      kconfig_root=self.root)
        effective = (self.output / "effective.gni").read_text()
        self.assertIn("LOSCFG_KNOWN = true\n", effective)
        self.assertNotIn("LOSCFG_ALSO", effective)
        self.assertIn("LOSCFG_COUNT = 16\n", effective)
        self.assertIn('LOSCFG_NAME = "value"\n', effective)
        header = (self.output / "liteos_asm_config.h").read_text()
        self.assertIn("#define LOSCFG_COUNT 0x10\n", header)
        self.assertIn('#define LOSCFG_NAME "value"\n', header)

    def test_numeric_booleans_and_integer_zero(self):
        config = self.write_config("LOSCFG_KNOWN=0\nLOSCFG_ALSO=1\nLOSCFG_COUNT=0\n")
        self.generate_config.generate(config, self.output, None, kconfig_root=self.root)
        self.assertEqual((self.output / "effective.gni").read_text(),
                         "LOSCFG_ALSO = true\nLOSCFG_COUNT = 0\n")
        header = (self.output / "liteos_asm_config.h").read_text()
        self.assertNotIn("LOSCFG_KNOWN", header)
        self.assertIn("#define LOSCFG_ALSO 1\n", header)
        self.assertIn("#define LOSCFG_COUNT 0\n", header)

    def test_hex_and_untyped_extension_preserve_numeric_values(self):
        (self.root / "Kconfig.board").write_text("config MASK\n    hex\n")
        config = self.write_config("LOSCFG_MASK=0x20\nLOSCFG_LOCAL=0\n")
        self.generate_config.generate(config, self.output, None, kconfig_root=self.root,
                                      allow_unknown=("LOCAL",))
        self.assertEqual((self.output / "effective.gni").read_text(),
                         "LOSCFG_MASK = 32\nLOSCFG_LOCAL = 0\n")
        self.assertIn("#define LOSCFG_MASK 0x20\n", (self.output / "liteos_asm_config.h").read_text())

    def test_type_mismatch_is_rejected_even_for_allowlisted_names(self):
        (self.root / "Kconfig.board").write_text("config MASK\n    hex\n")
        for entry in ("KNOWN=2", 'KNOWN="0"', "NAME=0", "COUNT=y", "COUNT=n", 'COUNT="0"', "MASK=-1"):
            with self.subTest(entry=entry), self.assertRaisesRegex(ValueError, "product.config:1: LOSCFG_"):
                self.generate_config.generate(self.write_config("LOSCFG_" + entry), self.output,
                                              None, kconfig_root=self.root, allow_unknown=("KNOWN",))

    def test_repeated_declarations_and_help_examples(self):
        extra = self.root / "Kconfig.board"
        extra.write_text("config KNOWN # shared option\n    def_bool y\n    help\n"
                         "        config COUNT\n            bool\n")
        config = self.write_config("LOSCFG_KNOWN=1\nLOSCFG_COUNT=0\n")
        self.generate_config.generate(config, self.output, None, kconfig_root=self.root)
        extra.write_text("config KNOWN\n    int\n")
        with self.assertRaisesRegex(ValueError, "conflicting Kconfig type for LOSCFG_KNOWN"):
            self.generate_config.generate(config, self.output, None, kconfig_root=self.root)

    def test_unknown_symbol_is_rejected(self):
        config = self.write_config("LOSCFG_UNKNOWN=y\n")
        with self.assertRaises(ValueError) as raised:
            self.generate_config.generate(config, self.output, None,
                                          kconfig_root=self.root)
        self.assertIn("LOSCFG_UNKNOWN", str(raised.exception))

    def test_unknown_symbol_can_be_allowed(self):
        config = self.write_config("LOSCFG_BOARD_LOCAL=y\n")
        self.generate_config.generate(
            config, self.output, None, kconfig_root=self.root,
            allow_unknown=("LOSCFG_BOARD_LOCAL",))
        self.assertIn("LOSCFG_BOARD_LOCAL = true",
                      (self.output / "effective.gni").read_text())

    def test_nested_allow_unknown_name_without_prefix(self):
        config = self.write_config("LOSCFG_BOARD_LOCAL=y\n")
        self.generate_config.generate(
            config, self.output, None, kconfig_root=self.root,
            allow_unknown=("BOARD_LOCAL",))

    def test_validation_is_skipped_without_kconfig_root(self):
        config = self.write_config("LOSCFG_UNKNOWN=y\n")
        self.generate_config.generate(config, self.output, None)
        self.assertIn("LOSCFG_UNKNOWN = true",
                      (self.output / "effective.gni").read_text())

    def test_malformed_entries_are_rejected(self):
        for text in ("BAD_NAME=y\n",
                     "LOSCFG_KNOWN=y\nLOSCFG_KNOWN=y\n",
                     "LOSCFG_KNOWN=maybe\n"):
            config = self.write_config(text)
            with self.assertRaises(ValueError):
                self.generate_config.generate(config, self.output, None,
                                              kconfig_root=self.root)

    def test_board_header_is_included(self):
        header = self.root / "board_static.h"
        header.write_text("/* board */\n")
        config = self.write_config("LOSCFG_KNOWN=y\n")
        self.generate_config.generate(config, self.output, header,
                                      kconfig_root=self.root)
        generated = (self.output / "target_config.h").read_text()
        self.assertIn(str(header.resolve()), generated)
        self.assertIn('#include "liteos_asm_config.h"', generated)

    def test_missing_board_header_is_rejected(self):
        config = self.write_config("LOSCFG_KNOWN=y\n")
        with self.assertRaises(ValueError):
            self.generate_config.generate(config, self.output,
                                          self.root / "missing.h",
                                          kconfig_root=self.root)

    def test_toolchain_commands_get_config_include(self):
        profile = self.root / "profile.json"
        profile.write_text(json.dumps({
            "cc": ["/usr/bin/cc", "-DFOO"],
            "asm": ["/usr/bin/cc", "-DFOO"],
            "musl_cc": ["/usr/bin/cc"],
            "musl_asm": ["/usr/bin/cc"],
            "ar": "/usr/bin/ar",
        }))
        config = self.write_config("LOSCFG_KNOWN=y\n")
        self.generate_config.generate(config, self.output, None, profile,
                                      kconfig_root=self.root)
        written = json.loads((self.output / "toolchain.json").read_text())
        config_header = f"-include{self.output.resolve() / 'liteos_asm_config.h'}"
        # C sources see the configuration before their first include, as
        # assembly sources do.
        self.assertEqual(written["cc"][:3],
                         ["/usr/bin/cc", f"-I{self.output.resolve()}", config_header])
        for kind in ("asm", "musl_cc", "musl_asm"):
            self.assertEqual(written[kind][:3],
                             ["/usr/bin/cc", f"-I{self.output.resolve()}", config_header])
        # Musl commands are updated in place, not replaced.
        self.assertEqual(written["musl_cc"][0], "/usr/bin/cc")


if __name__ == "__main__":
    unittest.main()
