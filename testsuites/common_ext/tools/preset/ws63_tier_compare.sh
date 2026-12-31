#!/bin/bash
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
#

set -uo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"   # .../kernel/liteos_m/testsuites/sample/tools/preset
ROOT="$(cd "$HERE/../../../../../.." && pwd)"
export ROOT
export HERE
RUN=$ROOT/testresult
TM=$RUN/tier_meas
ITP=$RUN/preset/itp002
RV_BIN=$ROOT/device/soc/hisilicon/ws63v100/sdk/tools/bin/compiler/riscv/cc_riscv32_musl_100/cc_riscv32_musl_fp/bin
FP=$ROOT/kernel/liteos_m/tools/footprint/footprint.py
GFS=$HERE/gen_flash_size.py
KLM=$ROOT/kernel/liteos_m
WV=$ROOT/vendor/hihope/ws63_m_testsuits/kernel_configs/debug.config
WBL=$RUN/backup/ws63_debug.config.baseline
WOUT=$ROOT/out/ws63_m/ws63_m_testsuits
WPRE=$ROOT/out/preloader/ws63_m_testsuits
FS_OUT=$ROOT/out/ws63_m/ws63_m
FS_DIR=$TM/ws63_flash_stat
LOG=$RUN/ws63_tier_compare.log
XLSX=$PWD/ws63_tier_compare.xlsx
FRESH=0

export PATH=$RV_BIN:/usr/local/bin:/usr/bin:/bin:$PATH

while [ $# -gt 0 ]; do
  case "$1" in
    --out)   XLSX=$2; shift 2 ;;
    --fresh) FRESH=1; shift ;;
    *)       echo "unknown argument $1 (usage: --out path.xlsx / --fresh)"; exit 1 ;;
  esac
done

: > "$LOG"
log() { echo "[$(date +%H:%M:%S)] $*" | tee -a "$LOG"; }
die() { log "FATAL: $*"; exit 1; }

if [ "${TIER_CMP_NO_LOCK:-0}" = 1 ]; then
  log "called by the parent pipeline (nightly): skip the task lock (the parent holds it)"
else
  exec 9>/tmp/nightly_case_replay.lock
  log "waiting for the task lock (queued behind nightly, up to 2h)..."
  flock -w 7200 9 || die "task lock wait timed out (is nightly still running?)"
fi

for f in "$FP" "$GFS" "$WV"; do
  [ -f "$f" ] || die "missing prerequisite file $f"
done
if [ ! -f "$WBL" ]; then
  log "baseline missing, bootstrapping from the vendor source: $WV → $WBL"
  mkdir -p "$(dirname "$WBL")"
  cp "$WV" "$WBL" || die "baseline bootstrap failed (copy $WV → $WBL)"
fi
[ -d "$RV_BIN" ] || die "missing ws63 riscv SDK toolchain $RV_BIN"
python3 -c "import openpyxl" 2>/dev/null || die "missing openpyxl"

artifacts_complete() {
  [ "$FRESH" = 1 ] && return 1
  local d t
  for t in tiny small standard; do
    d=$TM/ws63_$t
    [ -f "$d/OHOS_Image" ] && [ -f "$d/config.h" ] || return 1
    [ -s "$d/flash_total.txt" ] && [ "$(cat "$d/flash_total.txt" 2>/dev/null)" -gt 0 ] 2>/dev/null || return 1
  done
  return 0
}

flash_stat_complete() {
  [ "$FRESH" = 1 ] && return 1
  [ -f "$FS_DIR/OHOS_Image.map" ] || return 1
  [ -s "$FS_DIR/rom.txt" ] && [ "$(cat "$FS_DIR/rom.txt" 2>/dev/null)" -gt 0 ] 2>/dev/null || return 1
  return 0
}

FSC=$ROOT/vendor/hihope/ws63_m/kernel_configs/debug_flash_stat.config
FSD=$ROOT/vendor/hihope/ws63_m/kernel_configs/debug.config
FS_LOCK="${BOARD_LOCK_DIR:-$HOME/.cache/board_locks}/resource.lock"
FS_TIMEOUT="${FLASH_STAT_TIMEOUT_SEC:-600}"

do_flash_stat() {
  [ -f "$FSC" ] || { log "WARNING: missing $FSC, skipping the WS63 ROM measurement this round"; return 1; }
  [ -f "$FSD" ] || { log "WARNING: missing $FSD, skipping the WS63 ROM measurement this round"; return 1; }
  (
    exec 8>"$FS_LOCK"
    flock -w 300 8 || { echo "[flash_stat] resource lock wait timed out after 300s, giving up the ROM measurement this round"; exit 3; }
    cp -f "$FSD" "$FSD.bak_flash_stat"
    cp -f "$FSC" "$FSD"
    trap 'mv -f "$FSD.bak_flash_stat" "$FSD" 2>/dev/null' EXIT
    rm -rf "$FS_OUT" "$ROOT/out/preloader/ws63_m"
    cd "$ROOT" && export PATH="$RV_BIN:$PATH" \
      && timeout -k 5 "$FS_TIMEOUT" bash -c "hb set -p ws63_m && hb build -p ws63_m -f"
  ) >>"$LOG" 2>&1 || { log "WARNING: ws63 flash_stat build failed rc=$? (see $LOG), skipping the new ROM tracking entry this round"; return 1; }
  [ -f "$FS_OUT/OHOS_Image.map" ] || { log "WARNING: build succeeded but the map is missing: $FS_OUT/OHOS_Image.map"; return 1; }
  local STATS ROM FS_TEXT FS_RODATA FS_TOTAL
  STATS=$(awk '
    /^\.startup[ \t]/ { in_sec=1; sec_size=strtonum($3); next }
    /^\./             { in_sec=0 }
    !in_sec            { next }
    /^[ \t]+\./ && NF >= 3 && $2 ~ /^0x/ && $3 ~ /^0x/ {
        sz = strtonum($3); total += sz
        if ($1 ~ /\.rodata/) rodata += sz; else text += sz
        pending = ""; next
    }
    /^[ \t]+\.[^ \t]*$/ { pending = $1; next }
    /^[ \t]+0x/ && NF >= 2 && $2 ~ /^0x/ && pending != "" {
        sz = strtonum($2); total += sz
        if (pending ~ /\.rodata/) rodata += sz; else text += sz
        pending = ""; next
    }
    /^[ \t]*\*fill\*/ { next }
    END { printf "%d %d %d %d", total, text, rodata, sec_size }' "$FS_OUT/OHOS_Image.map") \
    || { log "WARNING: failed to parse the flash_stat map"; return 1; }
  read -r FS_TOTAL FS_TEXT FS_RODATA ROM <<< "$STATS"
  [ -n "$ROM" ] && [ "$ROM" -gt 0 ] 2>/dev/null || { log "WARNING: no .startup section in the map, ROM parsing failed"; return 1; }
  printf '%s\n' "$ROM" > "$FS_OUT/rom_text_rodata.txt"
  log "[flash_stat] ROM(.text+.rodata)=${ROM}B  breakdown: .text=${FS_TEXT}B .rodata=${FS_RODATA}B input sections total=${FS_TOTAL}B"
  return 0
}

if flash_stat_complete; then
  log "WS63 ROM data source: reuse $FS_DIR archive (rom comes from the build-time map parse)"
else
  log "== build the ws63 flash_stat image (debug_flash_stat.config, rom=.text+.rodata, inline measurement) =="
  if do_flash_stat && [ -s "$FS_OUT/rom_text_rodata.txt" ] && [ -f "$FS_OUT/OHOS_Image.map" ]; then
    rm -rf "$FS_DIR"; mkdir -p "$FS_DIR"
    cp "$FS_OUT/OHOS_Image.map" "$FS_DIR/"
    cp "$FS_OUT/rom_text_rodata.txt" "$FS_DIR/rom.txt"
    log "WS63 ROM measured (.text+.rodata): $(cat "$FS_DIR/rom.txt")B (config=vendor/hihope/ws63_m/kernel_configs/debug_flash_stat.config)"
  else
    log "WARNING: ws63 flash_stat build/parse failed (see $LOG), skipping the new WS63 ROM tracking entry this round"
  fi
fi

BUILD_MODE=0
restore_all() {
  if [ "$BUILD_MODE" = 1 ]; then
    log "== restore the vendor baseline (no source changes, nothing to restore) =="
    cp -f "$WBL" "$WV"
    if diff -q "$WBL" "$WV" >/dev/null 2>&1; then
      log "vendor restore verified identical"
    else
      log "WARNING: vendor still differs after restore, please check manually $WBL vs $WV"
    fi
    if [ "${SKIP_REBUILD:-0}" != 1 ]; then
      log "== final ws63 baseline rebuild =="
      if ( cd "$ROOT" && hb build -p ws63_m_testsuits -f >>"$LOG" 2>&1 ); then
        log "ws63 baseline rebuild done"
      else
        log "WARNING: baseline rebuild failed (see $LOG)"
      fi
    fi
  fi
}
trap restore_all EXIT

MODE=reuse
if artifacts_complete; then
  log "data source: reuse $TM/ws63_{tiny,small,standard} archive (footprint is re-measured, ROM comes from the build-time gen_flash_size output)"
else
  MODE=build
  BUILD_MODE=1
  log "data source: build the three clean tier measurement images on the spot (no source changes, only swap/restore the vendor config)"
  rm -f "$TM/workaround.marker"

  if [ -f "$ITP/ws63_tiny.config" ] && [ -f "$ITP/ws63_small.config" ] && [ -f "$ITP/ws63_standard.config" ]; then
    log "tier config source: itp002 (savemenuconfig output)"
  else
    log "itp002 tier config missing (stage 3 not run), falling back to the vendor baseline skeleton whitelist"
  fi
  python3 - <<'PYEOF' || die "failed to generate the measurement config"
import os, re
ROOT = os.environ["ROOT"]
SRC = f"{ROOT}/testresult/preset/itp002"
BASE = f"{ROOT}/testresult/backup/ws63_debug.config.baseline"
OUT = f"{ROOT}/testresult/tier_meas"
os.makedirs(OUT, exist_ok=True)
KEEP = re.compile(r"^LOSCFG_(PLATFORM_|ARCH_|CORTEX_M_|DW_APB_TIMER|KERNEL_RAM_PRESET|KERNEL_TICK|BASE_CORE_TSK_DEFAULT_STACK_SIZE)")
SKELETON_KEYS = ("LOSCFG_PLATFORM_WS63_M", "LOSCFG_ARCH_CACHE", "LOSCFG_ARCH_INTERRUPT_PREEMPTION",
                 "LOSCFG_KERNEL_TICK_PERIODIC", "LOSCFG_BASE_CORE_TSK_DEFAULT_STACK_SIZE",
                 "LOSCFG_DW_APB_TIMER")
itp_ok = all(os.path.exists(f"{SRC}/ws63_{t}.config") for t in ("tiny", "small", "standard"))
for tier in ("tiny", "small", "standard"):
    if itp_ok:
        lines = [l.rstrip("\n") for l in open(f"{SRC}/ws63_{tier}.config")
                 if not l.startswith("LOSCFG_") or KEEP.match(l)]
    else:
        lines = [l.rstrip("\n") for l in open(BASE) if l.startswith(SKELETON_KEYS)]
        lines += ["LOSCFG_KERNEL_RAM_PRESET=y", f"LOSCFG_KERNEL_RAM_PRESET_{tier.upper()}=y"]
    lines += ["LOSCFG_HWI_WITH_ARG=y",
              "# LOSCFG_KERNEL_TEST is not set", "# LOSCFG_NET_LWIP is not set"]
    open(f"{OUT}/ws63_{tier}_meas.config", "w").write("\n".join(lines) + "\n")
print("meas configs written (source: %s)" % ("itp002" if itp_ok else "baseline-skeleton"))
PYEOF

  FAILS=0
  for t in tiny small standard; do
    log "== build ws63 $t (clean full build) =="
    cp "$TM/ws63_${t}_meas.config" "$WV"
    rm -rf "$WOUT" "$WPRE"
    if ( cd "$ROOT" && hb build -p ws63_m_testsuits -f ) >>"$LOG" 2>&1; then
      d=$TM/ws63_$t; rm -rf "$d"; mkdir -p "$d"
      cp "$WOUT/OHOS_Image" "$WOUT/OHOS_Image.map" "$WOUT/config.h" "$WOUT/toolchain.ninja" "$d/"
      if python3 "$GFS" "$WOUT" --nm "$RV_BIN/riscv32-linux-musl-nm" --flash-size 524288 \
           > "$d/flash_size.txt" 2>"$d/flash_size.err" && \
         grep -oE "Flash total \(text\+rodata\): [0-9]+" "$d/flash_size.txt" | grep -oE "[0-9]+$" > "$d/flash_total.txt" && \
         [ -s "$d/flash_total.txt" ]; then
        log "BUILD OK: ws63 $t (ROM[nm text+rodata]=$(cat "$d/flash_total.txt")B)"
      else
        log "BUILD OK: ws63 $t (WARNING: gen_flash_size produced nothing, Excel falls back to the size scope)"
      fi
    else
      log "BUILD FAIL: ws63 $t (see $LOG)"
      FAILS=$((FAILS+1))
    fi
  done
  [ $FAILS -eq 0 ] || die "there are $FAILS tier builds failed"
fi

log "== RAM measurement (footprint) + expected value parsing (Kconfig) + Excel generation =="
python3 - "$XLSX" "$MODE" <<'PYEOF' 2>&1 | tee -a "$LOG" || die "comparison/Excel generation failed"
import datetime, json, os, re, subprocess, sys

XLSX, MODE = sys.argv[1], sys.argv[2]
ROOT = os.environ["ROOT"]
HERE = os.environ.get("HERE")
TM = f"{ROOT}/testresult/tier_meas"
KLM = f"{ROOT}/kernel/liteos_m"
FP = f"{KLM}/tools/footprint/footprint.py"
RV = f"{ROOT}/device/soc/hisilicon/ws63v100/sdk/tools/bin/compiler/riscv/cc_riscv32_musl_100/cc_riscv32_musl_fp/bin/riscv32-linux-musl-size"
FALLBACK = {"tiny": 2048, "small": 5120, "standard": 10240}
LAND = {"tiny": (1, 128), "small": (6, 512), "standard": (16, 512)}
TIERS = ("tiny", "small", "standard")
TIER_LABEL = {"tiny": "tiny MCU - TINY", "small": "small device - SMALL", "standard": "standard embedded - STANDARD"}

kc = open(f"{KLM}/kernel/Kconfig", errors="replace").read()
nominal, helps = {}, {}
for t in TIERS:
    m = re.search(rf"config KERNEL_RAM_PRESET_{t.upper()}\b(.*?)(?=\nconfig |\nif |\Z)", kc, re.S)
    h = ""
    if m:
        hm = re.search(r"help\n(.*?)(?=\nconfig |\nif |\Z)", m.group(1), re.S)
        h = " ".join(l.strip() for l in (hm.group(1) if hm else "").splitlines() if l.strip())
    helps[t] = h
    km = re.search(r"about (\d+(?:\.\d+)?)\s*KB of RAM", h)
    nominal[t] = int(float(km.group(1)) * 1024) if km else FALLBACK[t]
    if not km:
        print(f"[WARN] Kconfig help has no nominal value, {t} falls back to {FALLBACK[t]}B", file=sys.stderr)

rows = []
for t in TIERS:
    d = f"{TM}/ws63_{t}"
    r = subprocess.run(["python3", FP, "--out", d, "--output", f"{d}/fp"],
                       capture_output=True, text=True)
    txt = r.stdout + r.stderr
    m = re.search(r"RAM \u5408\u8ba1 \(\u4e0d\u542b\u8282\u70b9\u5f00\u9500\): (\d+)", txt)
    ram_total = int(m.group(1)) if m else None
    comp = {}
    sj = f"{d}/fp/summary.json"
    if os.path.exists(sj):
        tot = json.load(open(sj)).get("totals", {})
        comp = {k: tot.get(k) for k in ("ram_static", "stack", "dyn", "overhead")}
    else:
        m = re.search(r"RAM \u6784\u6210: \u9759\u6001\u7b26\u53f7 (\d+) \+ \u6808 (\d+) \+ \u52a8\u6001\u7533\u8bf7 (\d+) \(\+ \u5f00\u9500 (\d+)\)", txt)
        if m:
            comp = dict(zip(("ram_static", "stack", "dyn", "overhead"), map(int, m.groups())))
    rom, rom_src = None, "nm text+rodata"
    ft = f"{d}/flash_total.txt"
    if os.path.exists(ft) and open(ft).read().strip().isdigit() and int(open(ft).read().strip()) > 0:
        rom = int(open(ft).read().strip())
    sz = subprocess.run([RV, f"{d}/OHOS_Image"], capture_output=True, text=True).stdout
    last = sz.strip().splitlines()[-1].split()
    text_, data_, bss_ = (int(last[i]) for i in (0, 1, 2))
    if rom is None:
        rom, rom_src = text_ + data_, "size text+data (fallback)"
    ch = open(f"{d}/config.h", errors="replace").read()
    tsk = re.search(r"#define LOSCFG_BASE_CORE_TSK_LIMIT (\d+)", ch)
    idle = re.search(r"#define LOSCFG_BASE_CORE_TSK_IDLE_STACK_SIZE (\d+)", ch)
    rows.append({
        "tier": t, "ram_total": ram_total, "comp": comp, "rom": rom, "rom_src": rom_src,
        "text": text_, "data": data_, "bss": bss_,
        "tsk": int(tsk.group(1)) if tsk else None,
        "idle": int(idle.group(1)) if idle else None,
        "mtime": datetime.datetime.fromtimestamp(os.path.getmtime(f"{d}/config.h")).strftime("%F %H:%M"),
    })

head = subprocess.run(["git", "-C", KLM, "log", "--oneline", "-1", "--format=%h %s"],
                      capture_output=True, text=True).stdout.strip()

gen_time = datetime.datetime.now().strftime("%F %H:%M")

HISTF = f"{HERE}/ws63_rom_hist.json"
hist = []
if os.path.exists(HISTF):
    try:
        h = json.load(open(HISTF))
        if isinstance(h, list):
            hist = h
    except ValueError:
        hist = []
fs_rom, fs_mtime = None, None
if os.path.exists(f"{TM}/ws63_flash_stat/rom.txt"):
    v = open(f"{TM}/ws63_flash_stat/rom.txt").read().strip()
    if v.isdigit() and int(v) > 0:
        fs_rom = int(v)
        if os.path.exists(f"{TM}/ws63_flash_stat/OHOS_Image.map"):
            fs_mtime = datetime.datetime.fromtimestamp(
                os.path.getmtime(f"{TM}/ws63_flash_stat/OHOS_Image.map")).strftime("%F %H:%M")
fs_appended = False
if fs_rom is not None:
    last = hist[-1] if hist else None
    if not (last and last.get("rom") == fs_rom and last.get("mtime") == fs_mtime
            and last.get("head") == head):
        hist.append({"time": gen_time, "mtime": fs_mtime, "head": head, "rom": fs_rom,
                     "config": "debug_flash_stat.config"})
        fs_appended = True
        json.dump(hist, open(HISTF, "w"), ensure_ascii=False, indent=2)
fs_base = hist[0]["rom"] if hist else None

data = {"mode": MODE, "generated": gen_time,
        "git_head": head, "nominal": nominal, "helps": helps, "rows": rows,
        "ws63_rom": {"rom": fs_rom, "mtime": fs_mtime, "baseline": fs_base,
                     "history_len": len(hist), "appended": fs_appended}}
json.dump(data, open(f"{TM}/ws63_cmp_data.json", "w"), ensure_ascii=False, indent=2)

for row in rows:
    if row["ram_total"] is None:
        raise SystemExit(f"footprint output has no RAM total: {row['tier']}")

from openpyxl import Workbook
from openpyxl.styles import Alignment, Border, Font, PatternFill, Side
from openpyxl.utils import get_column_letter

HDR_FILL = PatternFill("solid", fgColor="1F4E79")
HDR_FONT = Font(bold=True, color="FFFFFF", size=10)
WARN_FILL = PatternFill("solid", fgColor="FFC7CE")
WARN_FONT = Font(color="9C0006", size=10, bold=True)
OK_FILL = PatternFill("solid", fgColor="C6EFCE")
OK_FONT = Font(color="006100", size=10)
NA_FILL = PatternFill("solid", fgColor="D9D9D9")
NA_FONT = Font(color="595959", size=10)
BODY = Font(size=10)
THIN = Border(*[Side(style="thin", color="BFBFBF")] * 4)
CENTER = Alignment(horizontal="center", vertical="center", wrap_text=True)
LEFT = Alignment(horizontal="left", vertical="top", wrap_text=True)
RIGHT = Alignment(horizontal="right", vertical="center")
NUM = '#,##0'
DEV = '+#,##0;-#,##0;0'

wb = Workbook()

def put_sheet(title, headers, widths):
    ws = wb.create_sheet(title)
    for ci, h in enumerate(headers, 1):
        c = ws.cell(1, ci, h)
        c.fill, c.font, c.alignment, c.border = HDR_FILL, HDR_FONT, CENTER, THIN
    for i, w in enumerate(widths, 1):
        ws.column_dimensions[get_column_letter(i)].width = w
    ws.freeze_panes = "A2"
    return ws

def put(ws, ri, ci, v, num=None, align=None, font=None, fill=None):
    c = ws.cell(ri, ci, v)
    c.border, c.font = THIN, font or BODY
    c.alignment = align or (RIGHT if num else CENTER)
    if num:
        c.number_format = num
    if fill:
        c.fill = fill
    return c

ws = put_sheet("Tier comparison",
               ["ws63 scenario", "RAM baseline (B)", "RAM latest (B)", "RAM delta (B)",
                "RAM verdict", "ROM baseline", "ROM latest (B)", "ROM scope", "ROM verdict"],
               [20, 15, 13, 12, 10, 22, 13, 13, 20, 12])
for i, row in enumerate(rows, 2):
    t = row["tier"]
    n, a = nominal[t], row["ram_total"]
    warn = a > n
    put(ws, i, 1, TIER_LABEL[t])
    put(ws, i, 2, n, NUM)
    put(ws, i, 3, a, NUM, font=WARN_FONT if warn else BODY, fill=WARN_FILL if warn else None)
    put(ws, i, 4, a - n, DEV, font=WARN_FONT if warn else BODY, fill=WARN_FILL if warn else None)
    put(ws, i, 5, "warning: above nominal" if warn else "pass",
        font=WARN_FONT if warn else OK_FONT, fill=WARN_FILL if warn else OK_FILL)
    put(ws, i, 6, "-(undefined)", font=NA_FONT)
    put(ws, i, 7, row["rom"], NUM)
    put(ws, i, 8, row["rom_src"], align=CENTER)
    put(ws, i, 9, "N/A", font=NA_FONT, fill=NA_FILL)

ws = put_sheet("RAM composition and scope calibration",
               ["ws63 scenario", "static symbols (B)", "stack (B)", "dynamic allocation (B)", "node overhead (B)", "RAM latest (B)",
                "calibrated scope static+dynamic (B)", "baseline (B)", "calibration ratio", "calibration verdict"],
               [20, 13, 10, 13, 13, 13, 19, 13, 10, 22])
for i, row in enumerate(rows, 2):
    t = row["tier"]
    cp = row["comp"]
    st, sk, dy = cp.get("ram_static"), cp.get("stack"), cp.get("dyn")
    n = nominal[t]
    put(ws, i, 1, TIER_LABEL[t])
    put(ws, i, 2, st if st is not None else "?", NUM if st is not None else None)
    put(ws, i, 3, sk if sk is not None else "?", NUM if sk is not None else None)
    put(ws, i, 4, dy if dy is not None else "?", NUM if dy is not None else None)
    put(ws, i, 5, cp.get("overhead", "?"), NUM if cp.get("overhead") is not None else None)
    put(ws, i, 6, row["ram_total"], NUM)
    if st is not None and dy is not None:
        cal = st + dy
        warn = cal > n
        put(ws, i, 7, cal, NUM, font=WARN_FONT if warn else BODY, fill=WARN_FILL if warn else None)
        put(ws, i, 8, n, NUM)
        put(ws, i, 9, f"{cal / n:.1f}×", font=WARN_FONT if warn else BODY, fill=WARN_FILL if warn else None)
        put(ws, i, 10, "warning: above nominal" if warn else "pass",
            font=WARN_FONT if warn else OK_FONT, fill=WARN_FILL if warn else OK_FILL)
    else:
        put(ws, i, 7, "?"); put(ws, i, 8, n, NUM); put(ws, i, 9, "?"); put(ws, i, 10, "N/A", font=NA_FONT, fill=NA_FILL)
r = len(rows) + 2
put(ws, r, 1, "size reference", font=NA_FONT)
for i, row in enumerate(rows, 2):
    put(ws, r, i, f"{row['tier'].upper()}: text={row['text']} data={row['data']} bss={row['bss']}",
        align=LEFT, font=NA_FONT)

ws = put_sheet("Tier landing check",
               ["ws63 scenario", "TSK_LIMIT baseline", "TSK_LIMIT latest", "IDLE_STACK expected (B)",
                "IDLE_STACK latest (B)", "verdict"],
               [20, 15, 15, 18, 18, 14])
for i, row in enumerate(rows, 2):
    t = row["tier"]
    et, ei = LAND[t]
    gt, gi = row["tsk"], row["idle"]
    ok = (gt == et) and (gi == ei)
    put(ws, i, 1, TIER_LABEL[t])
    put(ws, i, 2, et); put(ws, i, 3, gt if gt is not None else "?")
    put(ws, i, 4, ei, NUM); put(ws, i, 5, gi if gi is not None else "?", NUM)
    put(ws, i, 6, "identical" if ok else "deviation",
        font=OK_FONT if ok else WARN_FONT, fill=OK_FILL if ok else WARN_FILL)

ws = put_sheet("WS63 ROM",
               ["measured at", "code version", "WS63 ROM baseline (B)", "WS63 ROM latest (B)", "delta to baseline (B)", "verdict"],
               [17, 46, 18, 20, 15, 16])
if not hist:
    put(ws, 2, 1, "no WS63 ROM measurement yet (build failed or prerequisites missing, see ws63_tier_compare.log)",
        align=LEFT, font=NA_FONT)
else:
    for i, e in enumerate(hist):
        ri = 2 + i
        rom_, dev = e["rom"], e["rom"] - fs_base
        put(ws, ri, 1, e.get("time", "?"))
        put(ws, ri, 2, e.get("head", "?"), align=LEFT, font=BODY)
        put(ws, ri, 3, fs_base, NUM)
        put(ws, ri, 4, rom_, NUM,
            font=WARN_FONT if dev > 0 else BODY, fill=WARN_FILL if dev > 0 else None)
        put(ws, ri, 5, dev, DEV,
            font=WARN_FONT if dev > 0 else (OK_FONT if dev < 0 else NA_FONT),
            fill=WARN_FILL if dev > 0 else (OK_FILL if dev < 0 else None))
        put(ws, ri, 6, "warning: above baseline" if dev > 0 else ("below baseline" if dev < 0 else "unchanged"),
            font=WARN_FONT if dev > 0 else (OK_FONT if dev < 0 else NA_FONT),
            fill=WARN_FILL if dev > 0 else (OK_FILL if dev < 0 else None))

ws = put_sheet("Measurement notes", ["item", "content"], [22, 100])
notes = [
    ("generated at", f"{data['generated']}  (data source: {'reuse of the tier_meas archive' if MODE == 'reuse' else 'built by this script'})"),
    ("source baseline", head),
    ("artifact time", " / ".join(f"{r['tier'].upper()}={r['mtime']}" for r in rows)),
    ("expected value source", "kernel/liteos_m/kernel/Kconfig tier help nominal value (parsed dynamically, board independent):"),
] + [(f"  {t.upper()} help text", helps[t]) for t in TIERS] + [
    ("RAM measurement method", "tools/footprint/footprint.py kernel scope: static symbols + stack + dynamic allocation + node overhead (heap pools excluded); "
                   "command: python3 footprint.py --out tier_meas/ws63_<tier> --output .../fp"),
    ("ROM measurement method", "gen_flash_size.py(next to this script): nm -S symbol-level text+rodata (per-.o scan plus map fallback for assembly), "
                   "flash 512KB, .data excluded; must run on live artifacts (with obj/); in reuse mode the build-time output is taken"),
    ("ROM has no nominal value", "neither the implementation nor the tier description defines a ROM nominal value, so no verdict (N/A)"),
    ("WS63 ROM tracking method", "flash_stat_ws63.sh(next to this script): vendor/hihope/ws63_m/kernel_configs/"
     "debug_flash_stat.config builds the ws63_m product (LOSCFG_TEST_KERNEL_FLASH_STAT=y: the test suite is not built in, "
     "flash_link_ref.c references all public kernel APIs so they are not stripped, the firmware is nearly pure kernel); ROM = the .startup output section of the link map"
     "(.text*/.rodata* merged, alignment padding included) = .text+.rodata; history is kept in preset/ws63_rom_hist.json (next to this script)"
     " appended every round (deduplicated by rom+mtime+head), tracked in the 'WS63 ROM' sheet, the first entry is the baseline"),
    ("measurement scope", "clean tier kernel image: the itp002 tier config keeps only platform/architecture/tier lines, KERNEL_TEST=n and NET_LWIP=n, "
               "components outside the tier are left at the Kconfig defaults (IPC fully off and MUX=n under TINY, as the tier description requires; ws63 printf uses the kernel"
               " los_printf, no musl stdio dependency, so the MUX workaround of the qemu line is not needed)"),
    ("source intrusion", "none: the measurement never changes development code (the former measurement-only guards were removed, the root causes were fixed upstream: "
                 "the expiry buffer is initialized by the swtmr module, and the board-level SWTMR hardcoding was removed upstream); "
                 "the build entry only swaps and restores the vendor config (trap EXIT plus a diff check)"),
    ("warning rules", "RAM measured (footprint kernel total) > tier nominal value -> warning; "
                      "calibrated scope (static+dynamic) > nominal value -> warning; no verdict when ROM has no nominal value"),
]
for ri, (k, v) in enumerate(notes, 2):
    put(ws, ri, 1, k, align=LEFT, font=Font(size=10, bold=True))
    put(ws, ri, 2, v, align=LEFT)

del wb["Sheet"]
wb.save(XLSX)

print("=" * 60)
print("ws63 three tiers: RAM/ROM expected vs measured (above nominal -> warning)")
for row in rows:
    t = row["tier"]
    n, a = nominal[t], row["ram_total"]
    mark = "⚠ warning" if a > n else "pass"
    print(f"  {t.upper():<9} RAM {n:>6} → {a:>6} B ({a - n:+5}, {a / n:.1f}×) {mark}"
          f" | ROM {row['rom']:>6} B [{row['rom_src']}] N/A")
if fs_rom is not None and fs_base is not None:
    print(f"  WS63 ROM (flash_stat .text+.rodata): baseline {fs_base}B -> this round {fs_rom}B"
          f" (delta to baseline {fs_rom - fs_base:+d}B), {len(hist)} history entries [config=debug_flash_stat.config]"
          + (" warning: above baseline" if fs_rom - fs_base > 0 else ""))
else:
    print("  WS63 ROM (flash_stat .text+.rodata): no measurement yet")
print("=" * 60)
print(f"Excel: {XLSX}")
PYEOF

log "all done: $XLSX"
