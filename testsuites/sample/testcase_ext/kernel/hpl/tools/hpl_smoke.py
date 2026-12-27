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
# Synthetic HPL stream smoke test for the host decompressor tool.
# Stream: checkpoint + one format entry ("val is %d\n") + one args entry (42).
import struct
import subprocess
import sys
import tempfile
import os

CK_MAGIC, CK_VER = 0xDEADBEEF, 0x1
FMT_MAGIC, FRAG_MAGIC, ARGS_MAGIC = 0x4F3E89AD, 0x4F3E89AE, 0x4F3E89AF

FMT_STR = b"val is %d\n\x00"
FILENAME = b"f.c\x00"
FUNC = b"fn\x00"
ANALYSIS = 1  # 1 arg, type 0 (4 bytes)

# HplCompressedFormatEntry bitfields (LE, LSB first):
#  word1: entryType:4 | fmtAnalysisBytes:8 | linenum:20
#  word2: filenameLength:12 | funcStringLength:8 | formatStringLength:12
WORD1 = (1 & 0xF) | ((8 & 0xFF) << 4) | ((3 & 0xFFFFF) << 12)  # entryType=FORMAT_ENTRY(1), analysis 8B, line 3
WORD2 = (len(FILENAME) & 0xFFF) | ((len(FUNC) & 0xFF) << 12) | ((len(FMT_STR) & 0xFFF) << 20)
fmt_entry = struct.pack("<III", FMT_MAGIC, WORD1, WORD2) + struct.pack("<Q", ANALYSIS) + FILENAME + FUNC + FMT_STR

TS = 0x1122334455667788
args_payload = struct.pack("<I", 42)  # one 4-byte argument
total_len = 12 + 8 + len(args_payload)  # header + timestamp + args
#  word: entryType:4 | additionalTimeStampBytes:4 | protocolVersion:8 | totalEntryLength:16
aword = (3 & 0xF) | ((8 & 0xF) << 4) | ((CK_VER & 0xFF) << 8) | ((total_len & 0xFFFF) << 16)
args_entry = struct.pack("<III", ARGS_MAGIC, aword, 0) + struct.pack("<Q", TS) + args_payload  # formatId=0

stream = struct.pack("<II", CK_MAGIC, CK_VER) + fmt_entry + args_entry

with tempfile.NamedTemporaryFile(delete=False, suffix=".bin") as f:
    f.write(stream)
    path = f.name

tool = os.path.join(os.path.dirname(os.path.abspath(__file__)),
                    "..", "..", "..", "..", "..",
                    "kernel", "extended", "hpl", "mkDecompressor", "decompressor")
r = subprocess.run([tool, path], capture_output=True, text=True, timeout=10)
os.unlink(path)
print("stdout:", repr(r.stdout))
print("stderr:", repr(r.stderr))
ok = r.stdout == "val is 42\n"
print("SMOKE:", "PASS" if ok else "FAIL")
sys.exit(0 if ok else 1)
