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

"""Tests for the helpers used by build_archive.py."""

import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parent))
from archive_test_helpers import ARCHIVE_DIR, load_archive_module

MODULE = ARCHIVE_DIR / "build_archive.py"


class BuildArchiveTest(unittest.TestCase):
    def setUp(self):
        self.build_archive = load_archive_module("build_archive")
        self._tmp = tempfile.TemporaryDirectory()
        self.root = Path(self._tmp.name)

    def tearDown(self):
        self._tmp.cleanup()

    def make_tree(self, *names):
        paths = []
        for name in names:
            path = self.root / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text("")
            paths.append(path)
        return paths

    def test_musl_sources_use_the_musl_commands(self):
        musl = self.root / "musl"
        posix = self.root / "kernel/liteos_m/lib/posix"
        source, posix_source = self.make_tree("musl/src/string/strlen.c",
                                             "kernel/liteos_m/lib/posix/src/pthread.c")
        kernel_source, = self.make_tree("kernel/liteos_m/kernel/base/los_task.c")
        self.assertTrue(self.build_archive.uses_musl_command(source, musl, posix))
        self.assertTrue(self.build_archive.uses_musl_command(posix_source, musl, posix))
        self.assertFalse(self.build_archive.uses_musl_command(kernel_source, musl, posix))

    def test_posix_without_musl_uses_the_kernel_commands(self):
        posix = self.root / "kernel/liteos_m/lib/posix"
        posix_source, = self.make_tree("kernel/liteos_m/lib/posix/src/pthread.c")
        self.assertFalse(self.build_archive.uses_musl_command(posix_source, None, posix))

    def test_link_modules_creates_symlinks(self):
        source = self.root / "source"
        source.mkdir()
        link = self.root / "build/kernel/liteos_m/kernel"
        link.parent.mkdir(parents=True)
        self.build_archive.link_modules({link: source})
        self.assertTrue(link.is_symlink())
        self.assertEqual(link.resolve(), source.resolve())

    def test_link_modules_accepts_an_identical_existing_link(self):
        source = self.root / "source"
        source.mkdir()
        link = self.root / "link"
        link.symlink_to(source, target_is_directory=True)
        self.build_archive.link_modules({link: source})

    def test_link_modules_rejects_a_real_directory(self):
        source = self.root / "source"
        source.mkdir()
        link = self.root / "link"
        link.mkdir()
        with self.assertRaises(ValueError) as raised:
            self.build_archive.link_modules({link: source})
        self.assertIn("not a symlink", str(raised.exception))

    def test_link_modules_rejects_a_link_to_another_tree(self):
        source = self.root / "source"
        other = self.root / "other"
        source.mkdir()
        other.mkdir()
        link = self.root / "link"
        link.symlink_to(other, target_is_directory=True)
        with self.assertRaises(ValueError) as raised:
            self.build_archive.link_modules({link: source})
        self.assertIn("another source tree", str(raised.exception))

    def test_file_id_define(self):
        profile = self.root / "profile.json"
        profile.write_text(json.dumps({"cc": ["/usr/bin/cc"], "file_id_define": "FILE_ID"}))
        output = self.root / "los_init.o"
        with patch.object(self.build_archive.subprocess, "run") as run:
            self.build_archive.compile_source(str(profile), "cc", "los_init.c", str(output))
        defines = [arg for arg in run.call_args.args[0] if arg.startswith("-D")]
        self.assertEqual(defines, ["-DFILE_ID=LOS_INIT_C"])

    def test_module_cannot_override_profile_abi(self):
        profile = self.root / "profile.json"
        profile.write_text(json.dumps({"cc": ["/usr/bin/cc", "-mabi=ilp32d"]}))
        with self.assertRaisesRegex(ValueError, "-mabi=ilp32f overrides the cc profile"):
            self.build_archive.compile_source(str(profile), "cc", "task.c", "task.o", "-mabi=ilp32f")

    def test_default_product_gni_declares_an_empty_list(self):
        content = self.build_archive.read_extra_deps(None)
        self.assertIn("archive_extra_deps = []", content)

    def test_extra_deps_file_must_declare_the_list(self):
        path = self.root / "extra.gni"
        path.write_text("something_else = []\n")
        with self.assertRaises(ValueError):
            self.build_archive.read_extra_deps(path)

    def test_extra_deps_file_is_used_verbatim(self):
        path = self.root / "extra.gni"
        content = 'archive_extra_deps = [ "$LITEOSTOPDIR/fs/fatfs" ]\n'
        path.write_text(content)
        self.assertEqual(self.build_archive.read_extra_deps(path), content)

    def test_config_rejects_kconfig_input(self):
        config = self.root / "board.config"
        config.write_text("LOSCFG_ARCH_RISCV32=y\n")
        build_dir = self.root / "build"
        result = subprocess.run(
            [sys.executable, str(MODULE), "--config", str(config),
             "--toolchain", str(self.root / "profile.json"), "--build-dir", str(build_dir)],
            capture_output=True, text=True)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("generate_config.py", result.stderr)
        self.assertFalse(build_dir.exists())

    def test_tool_failures_exit_with_the_tool_status(self):
        profile = self.root / "profile.json"
        profile.write_text(json.dumps({"cc": ["/bin/sh", "-c", "exit 3"]}))
        result = subprocess.run(
            [sys.executable, str(MODULE), "--compile", str(profile), "cc", "task.c", "task.o"],
            capture_output=True, text=True)
        self.assertEqual(result.returncode, 3)
        self.assertNotIn("Traceback", result.stderr)
        config = self.root / "effective.gni"
        config.write_text("LOSCFG_ARCH_RISCV32 = true\n")
        profile.write_text(json.dumps({"cc": ["/bin/sh", "-c", "exit 0"],
                                       "asm": ["/bin/sh", "-c", "exit 0"],
                                       "ar": "/usr/bin/ar"}))
        result = subprocess.run(
            [sys.executable, str(MODULE), "--gn", "/bin/false", "--ninja", "/bin/false",
             "--config", str(config), "--toolchain", str(profile),
             "--build-dir", str(self.root / "build")],
            capture_output=True, text=True)
        self.assertEqual(result.returncode, 1)
        self.assertNotIn("Traceback", result.stderr)


GN = shutil.which(os.environ.get("LITEOS_M_GN_EXECUTABLE", "gn"))


@unittest.skipUnless(GN, "GN unavailable; set LITEOS_M_GN_EXECUTABLE to run these tests")
class ArchiveGraphTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.build_dir = self.root / "archive"
        self.profile = self.root / "toolchain.json"
        self.profile.write_text(json.dumps({"cc": ["/usr/bin/cc"], "asm": ["/usr/bin/cc"],
                                           "ar": "/usr/bin/ar"}))

    def generate(self, config, extra_dep=None):
        effective_config = self.root / "effective.gni"
        effective_config.write_text(config)
        # Exercise the real GN graph without a product compiler.
        cmd = [sys.executable, str(MODULE), "--gn", GN, "--ninja", shutil.which("true"),
               "--config", str(effective_config), "--toolchain", str(self.profile),
               "--build-dir", str(self.build_dir)]
        if extra_dep:
            extra_deps = self.root / "product.gni"
            extra_deps.write_text(f'archive_extra_deps = [ "{extra_dep}" ]\n')
            cmd.extend(["--extra-deps", str(extra_deps)])
        return subprocess.run(cmd, capture_output=True, text=True)

    def archive_inputs(self):
        # Inspect the archiver edge, since a target can exist outside the archive.
        ninja = (self.build_dir / "out/obj/liteos_m.ninja").read_text()
        edge = next(line for line in ninja.splitlines() if line.startswith("build obj/libliteos_m.a: "))
        return [Path(arg).name for arg in edge.split() if arg.endswith(".o")]

    def test_legacy_power_extra_dep_is_archived_once(self):
        config = "LOSCFG_ARCH_RISCV32 = true\nLOSCFG_KERNEL_PM = true\n"
        result = self.generate(config, "//kernel/liteos_m/kernel/extended/power")
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertEqual(self.archive_inputs().count("power.los_pm.o"), 1)

    def test_extra_dep_outside_standard_groups(self):
        result = self.generate("LOSCFG_ARCH_RISCV32 = true\n", "//kernel/liteos_m/lib/liteos_libc")
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn("liteos_libc.stub.o", self.archive_inputs())

    def describe(self, label, field):
        return subprocess.check_output([GN, "desc", "//out", label, field,
                                        "--root=" + str(self.build_dir)], text=True)

    def test_standard_modules_need_no_extra_deps(self):
        config = ("LOSCFG_ARCH_RISCV32 = true\nLOSCFG_KERNEL_PM = true\n"
                  "LOSCFG_KERNEL_TRACE = true\nLOSCFG_KERNEL_CPPSUPPORT = true\n"
                  "LOSCFG_KERNEL_DYNLOAD = true\nLOSCFG_KERNEL_LMS = true\n")
        result = self.generate(config)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        extended = "//kernel/liteos_m/kernel/extended/"
        objects = self.archive_inputs()
        for name in ("cppsupport.los_cppsupport.o", "trace.los_trace.o", "power.los_pm.o",
                     "dynload.los_ld_initlib.o", "lms.los_lms.o"):
            self.assertIn(name, objects)
        self.assertIn("trace/pipeline", self.describe(extended + "trace", "include_dirs"))
        self.assertIn("include/lowpower", self.describe(extended + "power", "include_dirs"))
        self.assertIn(extended + "include/", self.describe(extended + "cppsupport", "include_dirs"))

    def test_public_task_dependency_is_generated_out_of_tree(self):
        result = self.generate("LOSCFG_ARCH_RISCV32 = true\n")
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        header = self.build_dir / "public/los_percpu_pri.h"
        self.assertIn("#ifndef _LOS_ARCHIVE_PERCPU_FORWARD_H", header.read_text())
        includes = self.describe("//kernel/liteos_m:archive_headers", "include_dirs")
        self.assertNotIn("kernel/extended/include/", includes)
        self.assertNotIn("build/gn/common/public/", includes)

    def test_trace_serial_pipeline(self):
        result = self.generate("LOSCFG_ARCH_RISCV32 = true\nLOSCFG_KERNEL_TRACE = true\n"
                               "LOSCFG_TRACE_PIPELINE_SERIAL = true\n")
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn("trace.trace_pipeline_serial.o", self.archive_inputs())
        includes = self.describe("//kernel/liteos_m/kernel/extended/trace", "include_dirs")
        self.assertIn("trace/pipeline/serial", includes)

    def test_disabled_modules_do_not_export_includes_or_objects(self):
        result = self.generate("LOSCFG_ARCH_RISCV32 = true\n")
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        includes = self.describe("//kernel/liteos_m/kernel/base", "include_dirs")
        self.assertNotIn("kernel/extended/trace/", includes)
        self.assertNotIn("kernel/extended/cpup/", includes)
        self.assertNotIn("include/lowpower", includes)
        objects = self.archive_inputs()
        for name in ("trace.los_trace.o", "cppsupport.los_cppsupport.o", "power.los_pm.o"):
            self.assertNotIn(name, objects)

    def test_posix_without_musl_requires_an_explicit_dep(self):
        config = "LOSCFG_ARCH_RISCV32 = true\nLOSCFG_POSIX_API = true\n"
        result = self.generate(config)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("requires the POSIX module", result.stdout + result.stderr)
        result = self.generate(config, "//kernel/liteos_m/lib/posix")
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn("posix.errno.o", self.archive_inputs())

    def test_nuclei_requires_an_external_sdk(self):
        result = self.generate("LOSCFG_ARCH_RISCV32 = true\nLOSCFG_ARCH_RISCV_NUCLEI_DEMOSOC = true\n")
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("Nuclei SDK", result.stdout + result.stderr)

    def test_arch_does_not_override_external_abi(self):
        result = self.generate("LOSCFG_ARCH_RISCV32 = true\nLOSCFG_ARCH_RISCV_ISA_F = true\n")
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        path = self.build_dir / "out/obj/kernel/liteos_m/arch/risc-v/src/arch.ninja"
        text = path.read_text()
        self.assertNotIn("-march=", text)
        self.assertNotIn("-mabi=", text)

    def test_other_architecture_is_rejected(self):
        result = self.generate("LOSCFG_ARCH_ARM_AARCH32 = true\n")
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("requires LOSCFG_ARCH_RISCV32 = true", result.stdout + result.stderr)


if __name__ == "__main__":
    unittest.main()
