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
"""Entry point of the stackusage module suite (a Python mirror of the ICUNIT It_los_task.c suite registration).

Structure mirrors it_los_atomic_001.c and It_los_task.c:
  - it_stackusage_nnn() in it_stackusage_nnn.py only self-registers with test_add_case
  - this entry calls the registration functions in order, then icunit_run executes them and prints the board-style log
Prerequisites (real-image cases): the emulator and physical-board baseline archives under artifacts/ (board stage);
synthetic samples ship in fx/. When they are missing the case is reported as [Skipped] and not counted as FAIL.
Usage:  python3 it_stackusage.py [case ...]   (all by default)"""
import sys

from os_test import icunit_run
from it_stackusage_001 import it_stackusage_001
from it_stackusage_002 import it_stackusage_002
from it_stackusage_003 import it_stackusage_003
from it_stackusage_004 import it_stackusage_004
from it_stackusage_005 import it_stackusage_005
from it_stackusage_006 import it_stackusage_006
from it_stackusage_007 import it_stackusage_007
from it_stackusage_008 import it_stackusage_008
from it_stackusage_009 import it_stackusage_009
from it_stackusage_010 import it_stackusage_010
from it_stackusage_011 import it_stackusage_011
from it_stackusage_012 import it_stackusage_012
from it_stackusage_013 import it_stackusage_013
from it_stackusage_014 import it_stackusage_014
from it_stackusage_015 import it_stackusage_015
from it_stackusage_016 import it_stackusage_016
from it_stackusage_017 import it_stackusage_017
from it_stackusage_018 import it_stackusage_018
from it_stackusage_019 import it_stackusage_019
from it_stackusage_020 import it_stackusage_020
from it_stackusage_021 import it_stackusage_021
from it_stackusage_022 import it_stackusage_022
from it_stackusage_023 import it_stackusage_023
from it_stackusage_031 import it_stackusage_031

it_stackusage_001()
it_stackusage_002()
it_stackusage_003()
it_stackusage_004()
it_stackusage_005()
it_stackusage_006()
it_stackusage_007()
it_stackusage_008()
it_stackusage_009()
it_stackusage_010()
it_stackusage_011()
it_stackusage_012()
it_stackusage_013()
it_stackusage_014()
it_stackusage_015()
it_stackusage_016()
it_stackusage_017()
it_stackusage_018()
it_stackusage_019()
it_stackusage_020()
it_stackusage_021()
it_stackusage_022()
it_stackusage_023()
it_stackusage_031()


def it_suite_stackusage(only=None):
    return icunit_run(only)

if __name__ == "__main__":
    sys.exit(1 if it_suite_stackusage(sys.argv[1:] or None) else 0)
