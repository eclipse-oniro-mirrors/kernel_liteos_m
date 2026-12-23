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

"""Check that CMake revalidates effective configuration before GN generation."""

import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
from archive_test_helpers import ARCHIVE_DIR

GN = shutil.which(os.environ.get("LITEOS_M_GN_EXECUTABLE", "gn"))


@unittest.skipUnless(GN and shutil.which("cmake") and shutil.which("true"),
                     "requires CMake, GN and true")
class CMakeIncrementalTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.build = self.root / "build"
        self.inputs = self.root / "inputs"
        self.inputs.mkdir()
        (self.inputs / "Kconfig").write_text("config ARCH_RISCV32\n    bool\n")
        self.option = self.inputs / "Kconfig.module"
        self.option.write_text("config KERNEL_CPPSUPPORT\n    bool\n")
        (self.root / "product.config").write_text("LOSCFG_ARCH_RISCV32=1\nLOSCFG_KERNEL_CPPSUPPORT=0\n")
        (self.root / "profile.json").write_text(json.dumps({
            "cc": ["/usr/bin/cc"], "asm": ["/usr/bin/cc"], "ar": "/usr/bin/ar"}))
        # Run the real generator and GN, without requiring an RV32 compiler.
        (self.root / "CMakeLists.txt").write_text(f'''cmake_minimum_required(VERSION 3.14)
project(incremental NONE)
set(LITEOS_M_GN_KCONFIG_ROOT inputs)
set(LITEOS_M_GN_CONFIG "${{CMAKE_CURRENT_SOURCE_DIR}}/product.config")
set(LITEOS_M_GN_TOOLCHAIN "${{CMAKE_CURRENT_SOURCE_DIR}}/profile.json")
set(LITEOS_M_GN_EXECUTABLE "{GN}")
set(LITEOS_M_NINJA_EXECUTABLE "{shutil.which('true')}")
include("{ARCHIVE_DIR}/LiteOSMArchive.cmake")
foreach(name gn_archive gn_port)
    get_target_property(dirs liteos_m::${{name}} INTERFACE_INCLUDE_DIRECTORIES)
    file(WRITE "${{CMAKE_BINARY_DIR}}/${{name}}.txt" "${{dirs}}")
endforeach()
''')
        self.cmake("-S", self.root, "-B", self.build)

    def cmake(self, *args, error=None):
        result = subprocess.run(["cmake", *args], text=True, stdout=subprocess.PIPE,
                                stderr=subprocess.STDOUT)
        if error:
            self.assertNotEqual(result.returncode, 0, result.stdout)
            self.assertIn(error, result.stdout)
        else:
            self.assertEqual(result.returncode, 0, result.stdout)

    def test_consumer_and_port_header_order(self):
        self.cmake("--build", self.build)
        root = ARCHIVE_DIR.parents[2]
        config = self.build / "config"
        public = [Path(p) for p in (self.build / "gn_archive.txt").read_text().split(";")]
        port = [Path(p) for p in (self.build / "gn_port.txt").read_text().split(";")]
        gn = subprocess.check_output([GN, "desc", "//out", "//kernel/liteos_m:archive_headers",
                                      "include_dirs", "--root=" + str(self.build / "archive")], text=True)
        self.assertEqual(port, [config] + [root / line[len("//kernel/liteos_m/"):]
                                           for line in gn.splitlines()])
        private = root / "kernel/base/include"
        self.assertIn(private, port)
        self.assertEqual(public[:-1], [p for p in port if p != private])
        self.assertNotIn(root / "kernel/extended/include", port)
        self.assertNotIn(root / "kernel/extended/cpup", port)
        self.assertNotIn(root / "kernel/extended/trace", port)
        for name in ("los_sched_pri.h", "los_cppsupport_pri.h", "los_hpl_pri.h"):
            self.assertFalse(any((p / name).exists() for p in public), name)

    def test_task_dependency_is_ready_before_build(self):
        for config in ("product.config", "product.gni"):
            with self.subTest(config=config):
                if config.endswith(".gni"):
                    (self.root / config).write_text("LOSCFG_ARCH_RISCV32 = true\n")
                    source = self.root / "CMakeLists.txt"
                    source.write_text(source.read_text().replace("product.config", config))
                    self.cmake("-S", self.root, "-B", self.build)
                dirs = (self.build / "gn_archive.txt").read_text().split(";")
                output = Path(dirs[-1])
                self.assertIn(self.build, output.parents)
                header = output / "los_percpu_pri.h"
                self.assertEqual(list(output.iterdir()), [header])
                private = ARCHIVE_DIR.parents[2] / "kernel/base/include" / header.name
                self.assertIn(f'#include "{private}"', header.read_text())
                before = header.stat().st_mtime_ns
                self.cmake("-S", self.root, "-B", self.build)
                self.assertEqual(before, header.stat().st_mtime_ns)

    def test_repeated_inclusion_reuses_the_targets(self):
        module = f"{ARCHIVE_DIR}/LiteOSMArchive.cmake"
        source = self.root / "CMakeLists.txt"
        # Included again in the same directory and from a subdirectory.
        source.write_text(source.read_text() + f'include("{module}")\nadd_subdirectory(dup)\n')
        (self.root / "dup").mkdir()
        (self.root / "dup" / "CMakeLists.txt").write_text(f'include("{module}")\n')
        self.cmake("-S", self.root, "-B", self.build)

    def test_profile_change_rechecks_abi_before_gn(self):
        profile = self.root / "profile.json"
        data = json.loads(profile.read_text())
        data["cc"].append("-march=rv64gc")
        profile.write_text(json.dumps(data))
        self.cmake("--build", self.build, error="expected an RV32 ISA")
        self.assertFalse((self.build / "archive/out/build.ninja").exists())

    def test_product_abi_checked_for_both_config_formats(self):
        (self.root / "profile.json").write_text(json.dumps({
            "cc": ["/usr/bin/cc", "-mabi=ilp32d"], "asm": ["/usr/bin/cc", "-mabi=ilp32d"],
            "ar": "/usr/bin/ar"}))
        source = self.root / "CMakeLists.txt"
        for config in ("product.config", "product.gni"):
            if config.endswith(".gni"):
                (self.root / config).write_text("LOSCFG_ARCH_RISCV32 = true\n")
                source.write_text(source.read_text().replace("product.config", config))
            for kind in ("BOARD", "BOARD_ASM", "LINK"):
                with self.subTest(config=config, kind=kind):
                    self.cmake("-S", self.root, "-B", self.root / (config + kind),
                               f"-DLITEOS_M_GN_{kind}_FLAGS=-mabi=ilp32d;SHELL:-mabi=ilp32f",
                               error=kind.lower().replace("_", " ") + ": -mabi=ilp32f conflicts")

    def test_type_change_and_boolean_source_selection(self):
        self.cmake("--build", self.build)
        effective = self.build / "config/effective.gni"
        graph = self.build / "archive/out/obj/liteos_m.ninja"
        self.assertNotIn("LOSCFG_KERNEL_CPPSUPPORT", effective.read_text())
        self.assertNotIn("cppsupport.los_cppsupport.o", graph.read_text())
        self.option.write_text("config KERNEL_CPPSUPPORT\n    int\n")
        self.cmake("--build", self.build)
        self.assertIn("LOSCFG_KERNEL_CPPSUPPORT = 0", effective.read_text())
        self.assertIn("cppsupport.los_cppsupport.o", graph.read_text())

    def test_added_and_removed_files_match_clean_configure(self):
        nested = self.inputs / "board/Kconfig.extra"
        nested.parent.mkdir()
        nested.write_text("config KERNEL_CPPSUPPORT\n    int\n")
        self.cmake("--build", self.build, error="conflicting Kconfig type")
        nested.write_text("config KERNEL_CPPSUPPORT\n    bool\n")
        self.cmake("--build", self.build)
        nested.unlink()
        self.option.unlink()
        error = "symbols not defined by Kconfig: LOSCFG_KERNEL_CPPSUPPORT"
        self.cmake("--build", self.build, error=error)
        self.cmake("-S", self.root, "-B", self.root / "clean", error=error)


if __name__ == "__main__":
    unittest.main()
