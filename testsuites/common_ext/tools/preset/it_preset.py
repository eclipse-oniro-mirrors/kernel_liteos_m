#!/usr/bin/env python3
# Copyright (c) 2026-2026 Huawei Device Co., Ltd. All rights reserved.
#
# Redistribution and use in source and binary forms, with or without modification,
# are permitted provided that the following conditions are met:
#
# 1. Redistributions of source code must retain the above copyright notice, this list of
# conditions and the following disclaimer.
#
# 2. Redistributions in binary form must reproduce the above copyright notice, this list
# of conditions and the following disclaimer in the documentation and/or other materials
# provided with the distribution.
#
# 3. Neither the name of the copyright holder nor the names of its contributors may be used
# to endorse or promote products derived from this software without specific prior written
# permission.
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
"""Entry point of the preset module suite (a Python mirror of the ICUNIT It_los_task.c suite registration).

Structure mirrors it_los_atomic_001.c and It_los_task.c:
  - it_preset_nnn() in it_preset_nnn.py only self-registers with test_add_case
  - this entry calls the registration functions in order, then icunit_run executes them and prints the board-style log
Results go to testresult/preset/<case>/result.md; the ItPreset002 tier outputs go to itp002/.
Usage:  python3 it_preset.py [case ...]   (all by default)"""
import sys

from os_test import icunit_run
from it_preset_001 import it_preset_001
from it_preset_002 import it_preset_002
from it_preset_003 import it_preset_003
from it_preset_004 import it_preset_004
from it_preset_005 import it_preset_005
from it_preset_006 import it_preset_006
from it_preset_007 import it_preset_007
from it_preset_008 import it_preset_008
from it_preset_009 import it_preset_009
from it_preset_013 import it_preset_013
from it_preset_014 import it_preset_014

it_preset_001()
it_preset_002()
it_preset_003()
it_preset_004()
it_preset_005()
it_preset_006()
it_preset_007()
it_preset_008()
it_preset_009()
it_preset_013()
it_preset_014()


def it_suite_preset(only=None):
    return icunit_run(only)

if __name__ == "__main__":
    sys.exit(1 if it_suite_preset(sys.argv[1:] or None) else 0)
