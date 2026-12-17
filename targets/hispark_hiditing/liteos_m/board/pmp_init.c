/*
 * Copyright (c) 2026 HiSilicon (Shanghai) Technologies Co., Ltd.
 * Description: HI3322 PMP initialization — adapted from hs-fbb pmp_config.c.
 *
 * Sets up PMP entries 18-31 for the app (REE) memory regions, mirroring
 * hs-fbb's pmp_config.c. Entries 0-15 are managed by SSB/seliteos (TEE).
 *
 * Hi3322 PMP CSR layout:
 *   pmpcfg0-7:   0x3A0-0x3A7  (4 entries per 32-bit register)
 *   pmpaddr0-15: 0x3B0-0x3BF  (standard RISC-V)
 *   pmpaddr16-31: 0x3C0-0x3CF (custom)
 *   memattr0-15: 0xBC0-0xBCF  (custom)
 *   memattr16-31: 0xBD0-0xBDF (custom)
 *
 * pmpcfg byte format (Hi3322 custom):
 *   bit 7:   L (locked)
 *   bits 6:5: reserved
 *   bits 4:3: A (0=off, 1=TOR, 2=NA4, 3=NAPOT)
 *   bit 2:   X (execute)
 *   bit 1:   W (write)
 *   bit 0:   R (read)
 *
 * NAPOT pmpaddr = (base_addr + (size / 2) - 1) >> 2
 *
 * BOX layout (LOSCFG_BOX, see board.ld.in). PMP matching is lowest-entry-
 * first, so every entry that serves user mode sits below the kernel entry
 * covering the same addresses. pmpcfg byte = L | A=NAPOT | R/W/X; this core
 * runs with mseccfg = MML|MMWP|RLB, i.e. the MML encoding table (see also
 * arch/risc-v/box/los_box_dispatch.h):
 *   L=1: M-mode rule    0x9B = M RW   0x9D = M RX   0x9E = M RX / U X (code,
 *        EXECUTE-ONLY for U)   0x9F = M R / U R (shared read-only data)
 *   L=0: U-mode rule    0x1A = M RW / U R           0x1E = M RW / U RW (shared data)
 *   MMWP: an M-mode access matching no entry is denied; RLB: L=1 entries stay rewritable.
 *   16 box RODATA slot 0x9F   dynamic (BoxMpuSwitch) 24 user window 32K   0x1A  M RW / U R
 *   17 SFC regs        0x9B   M RW                  25 norflash 32MB     0x9D  M RX
 *   18 COMMON text     0x9E   M RX / U X            26 DTCM 1MB          0x9B  M RW
 *   19 dynload DSO pool 0x9B/0x9D (RW/RX flip)      27 box data slots    0x9B  M RW (128K @0x10020000)
 *   20 itcm + bootrom  0x9D   M RX                  28 soc regs / 29 sharedram 0x9B
 *   21 box TEXT slot   0x9E   dynamic (BoxMpuSwitch)   30 CLIC / 31 0x22000000  0x9B/0x9B
 *   22 box DATA slot   0x1E   dynamic (BoxMpuSwitch)
 *   23 COMMON data     0x1E   M RW / U RW
 * The box text slot splits at its midpoint (boxes.ld pads .rodata there and
 * the dispatcher derives both halves from boxTextStart/EndAddr): 21 covers
 * the lower half (code, U X only), 16 the upper half (rodata, U R / M R).
 * COMMON rodata is therefore not in the 0x9E COMMON flash entry:
 * board.ld.in places it in USER_READONLY_RAM (24, U R) and reset_vector.S
 * copies it from flash.
 * Entries 16/21/22 are left OFF here (MpuLayoutInit / the dispatcher own them);
 * only their memattr CSRs are preset because the dispatcher writes
 * pmpaddr/pmpcfg alone. 27 keeps both box data slots reachable from M-mode
 * while 16/21/22 are OFF on kernel tasks (OsBoxInit image copy, box destroy).
 *
 * A plain L=0 RWX=0 entry (0x18) denies M-mode too, and SSB's stale entry 24
 * (0x1E, device attr, 256MB @0x20000000) shadows anything above it until
 * rewritten. Write order is therefore load-bearing: kernel entries first,
 * then 23 -> 24 -> 18, because once 18 is narrowed to COMMON the kernel XIP
 * code depends on 25 alone and must not fall through to the stale 24.
 */

#include "los_compiler.h"
#include "los_config.h"
#include "los_debug.h"
#include "soc.h"          /* HI3322_DYNLOAD_POOL_BASE / HI3322_DYNLOAD_POOL_SIZE */
#include "pmp_init.h"

/* pmpcfg byte with A=NAPOT(3). Under mseccfg.MML=1 L selects the audience:
 * 1 = M-mode rule, 0 = U-mode rule, and the R/W/X patterns follow the MML
 * table at the top, so \rwx is one of those byte encodings, not a plain
 * permission set. */
#define PMPCFG_NAPOT_LOCKED(rwx)    (0x80 | (0x3 << 3) | (rwx))
#define PMPCFG_NAPOT_UNLOCKED(rwx)  ((0x3 << 3) | (rwx))

#define RWX_NONE           0x0
#define RWX_R              0x1
#define RWX_W              0x2   /* L=0 only: MML "M RW / U R" (0x1A) */
#define RWX_RW             0x3
#define RWX_RX             0x5
#define RWX_WX             0x6   /* L=0: MML "M RW / U RW" (0x1E); L=1: "M RX / U X" (0x9E) */

#define MEM_ATTR_DEVICE              0
#define MEM_ATTR_NON_CACHEABLE       2
#define MEM_ATTR_WB_RALLOCATE        7

#define MEMATTR_LOW4_MASK            0x0Fu
#define MEMATTR_LOW4_CLEAR_MASK      0xFFFFFFF0u

/* CSR addresses */
#define CSR_PMPCFG4    0x3A4
#define CSR_PMPCFG5    0x3A5
#define CSR_PMPCFG6    0x3A6
#define CSR_PMPCFG7    0x3A7

#define CSR_PMPADDR17  0x3C1
#define CSR_PMPADDR18  0x3C2
#define CSR_PMPADDR19  0x3C3
#define CSR_PMPADDR20  0x3C4
#define CSR_PMPADDR21  0x3C5
#define CSR_PMPADDR22  0x3C6
#define CSR_PMPADDR23  0x3C7
#define CSR_PMPADDR24  0x3C8
#define CSR_PMPADDR25  0x3C9
#define CSR_PMPADDR26  0x3CA
#define CSR_PMPADDR27  0x3CB
#define CSR_PMPADDR28  0x3CC
#define CSR_PMPADDR29  0x3CD
#define CSR_PMPADDR30  0x3CE
#define CSR_PMPADDR31  0x3CF

#define CSR_MEMATTR16  0xBD0
#define CSR_MEMATTR17  0xBD1
#define CSR_MEMATTR18  0xBD2
#define CSR_MEMATTR19  0xBD3
#define CSR_MEMATTR20  0xBD4
#define CSR_MEMATTR21  0xBD5
#define CSR_MEMATTR22  0xBD6
#define CSR_MEMATTR23  0xBD7
#define CSR_MEMATTR24  0xBD8
#define CSR_MEMATTR25  0xBD9
#define CSR_MEMATTR26  0xBDA
#define CSR_MEMATTR27  0xBDB
#define CSR_MEMATTR28  0xBDC
#define CSR_MEMATTR29  0xBDD
#define CSR_MEMATTR30  0xBDE
#define CSR_MEMATTR31  0xBDF

static inline __attribute__((always_inline)) void write_csr_num(uint32_t csr, uint32_t val)
{
    __asm__ volatile("csrw %0, %1" :: "i"(csr), "r"(val));
}

static inline __attribute__((always_inline)) uint32_t read_csr_num(uint32_t csr)
{
    uint32_t val;
    __asm__ volatile("csrr %0, %1" : "=r"(val) : "i"(csr));
    return val;
}

static inline __attribute__((always_inline)) uint32_t napot_addr(uint32_t base, uint32_t size)
{
    return (base + (size >> 1) - 1) >> 2;
}

static inline __attribute__((always_inline)) void set_memattr(uint32_t memattr_csr, uint8_t memattr)
{
    uint32_t v = read_csr_num(memattr_csr);
#ifdef LOSCFG_BOX
    /* The SDK writes the attribute nibble to both the inner [3:0] and the
     * outer [7:4] field. Bits 4-7 are not kept by this core, so the extra
     * nibble is SDK parity only. Bits above 7 (NS / ME / the hardware-set
     * bit 16) are preserved. */
    v = (v & ~0xFFu) | (memattr & MEMATTR_LOW4_MASK) | ((memattr & MEMATTR_LOW4_MASK) << 4);
#else
    /* hs-fbb pmp_set_mem_attr: preserve upper 28 bits, only set low 4.
     * The upper bits include the auto-set "valid/M-mode access" flag
     * (bit 16, observed set in all entries after init). Writing just
     * the low 4 bits keeps that flag intact. */
    v = (v & MEMATTR_LOW4_CLEAR_MASK) | (memattr & MEMATTR_LOW4_MASK);
#endif
    write_csr_num(memattr_csr, v);
}

static inline __attribute__((always_inline)) void set_pmp_cfg_byte(uint32_t pmpcfg_csr, uint32_t entry_in_reg, uint8_t cfg)
{
    uint32_t shift = entry_in_reg * 8;
    uint32_t mask = 0xFF << shift;
    uint32_t reg = read_csr_num(pmpcfg_csr);
    reg = (reg & ~mask) | ((uint32_t)cfg << shift);
    write_csr_num(pmpcfg_csr, reg);
}

/* L=1 rule (M-mode rule under MML): kernel-only regions and the shared-code
 * encoding; rewritable because RLB is set. */
static inline __attribute__((always_inline)) void set_pmp_entry(uint32_t pmpaddr_csr, uint32_t memattr_csr,
                          uint32_t pmpcfg_csr, uint32_t entry_in_reg,
                          uint32_t base_addr, uint32_t size,
                          uint8_t memattr, uint8_t rwx)
{
    uint32_t addr = napot_addr(base_addr, size);
    uint8_t cfg = PMPCFG_NAPOT_LOCKED(rwx);

    write_csr_num(pmpaddr_csr, addr);
    set_memattr(memattr_csr, memattr);

    set_pmp_cfg_byte(pmpcfg_csr, entry_in_reg, cfg);
}

#ifdef LOSCFG_BOX
/* L=0 rule: see the MML table at the top of this file (0x1A = M RW / U R,
 * 0x1E = M RW / U RW). The memattr still carries the region's cache
 * attributes. */
static inline __attribute__((always_inline)) void set_pmp_entry_unlocked(uint32_t pmpaddr_csr, uint32_t memattr_csr,
                          uint32_t pmpcfg_csr, uint32_t entry_in_reg,
                          uint32_t base_addr, uint32_t size,
                          uint8_t memattr, uint8_t rwx)
{
    uint32_t addr = napot_addr(base_addr, size);
    uint8_t cfg = PMPCFG_NAPOT_UNLOCKED(rwx);

    write_csr_num(pmpaddr_csr, addr);
    set_memattr(memattr_csr, memattr);

    set_pmp_cfg_byte(pmpcfg_csr, entry_in_reg, cfg);
}
#endif


#ifdef LOSCFG_BOX
/* Kernel entries, see the table at the top of this file:
 *   X(entry, pmpcfg reg index, byte in reg, base, size, memattr, rwx)
 * All in the L=1 shape (M-mode gets the bits, L locks). The CSR helpers take
 * the register number as an "i" operand, so every CSR number must stay a
 * compile-time constant (and every line of this definition needs its
 * trailing backslash, comment lines included). */
#define PMP_KERNEL_ONLY_ENTRIES(X) \
    /* 25: norflash 32MB @0x26000000, cacheable; 18 (COMMON) and 21 (box text) carve it */ \
    X(25, 6, 1, 0x26000000, 0x02000000, MEM_ATTR_WB_RALLOCATE, RWX_RX) \
    /* 26: dtcm 1MB @0x10000000; 22 (box data), 23 (COMMON data), 24 (user RO) carve it */ \
    X(26, 6, 2, 0x10000000, 0x00100000, MEM_ATTR_NON_CACHEABLE, RWX_RW) \
    /* 20: itcm + bootrom 512KB @0x0 (19 = dynload pool stays below it) */ \
    X(20, 5, 0, 0x00000000, 0x00080000, MEM_ATTR_NON_CACHEABLE, RWX_RX) \
    /* 27: box data slots (BOX_A_RAM 64K @0x10020000 + BOX_B_RAM 64K @0x10030000 \
     * inside one 128K NAPOT @0x10020000): the kernel's permanent access to \
     * box memory. Entries 21/22 cover only the CURRENT box and are OFF on \
     * kernel tasks (dispatcher), yet the kernel touches both slots with them \
     * off (OsBoxInit copies the data image and builds the entry stacks; box \
     * destroy/restart walks the box heap from a kernel task). No L2M entry \
     * (4MB @0x20000000 in the non-BOX layout): nothing in this build uses L2M. */ \
    X(27, 6, 3, 0x10020000, 0x00020000, MEM_ATTR_NON_CACHEABLE, RWX_RW) \
    /* 28: soc registers 256MB @0x50000000, device */ \
    X(28, 7, 0, 0x50000000, 0x10000000, MEM_ATTR_DEVICE, RWX_RW) \
    /* 29: sharedram 64MB @0x80000000 */ \
    X(29, 7, 1, 0x80000000, 0x04000000, MEM_ATTR_NON_CACHEABLE, RWX_RW) \
    /* 30: CLIC registers 256MB @0xB0000000, device */ \
    X(30, 7, 2, 0xB0000000, 0x10000000, MEM_ATTR_DEVICE, RWX_RW) \
    /* 31: 16MB "background" @0x22000000; overwrites SSB's stale 0x9D (RX
     * Locked) that could silently deny DTCM writes */ \
    X(31, 7, 3, 0x22000000, 0x01000000, MEM_ATTR_NON_CACHEABLE, RWX_RW) \
    /* 17: SFC control registers 8KB @0x28000000, device */ \
    X(17, 4, 1, 0x28000000, 0x00002000, MEM_ATTR_DEVICE, RWX_RW)

/* pmpaddr n (n >= 16) = 0x3C0 + n - 16 = 0x3B0 + n; memattr n = 0xBC0 + n. */
#define PMP_SET_LOCKED(n, cfg, byte, base, size, attr, rwx) \
    set_pmp_entry(0x3B0u + (n), 0xBC0u + (n), 0x3A0u + (cfg), (byte), (base), (size), (attr), (rwx));

#endif

void pmp_init(void)
{
#ifdef LOSCFG_BOX
    /* Box layout - see the table at the top of this file. Region bases/sizes
     * are the board.ld.in MEMORY windows (boxes_conf.h carries the same
     * numbers); every window is power-of-two sized and naturally aligned.
     *
     * Write order matters: the kernel-only blanket entries (norflash, DTCM,
     * ITCM, devices) go FIRST, the user-visible carve-outs LAST. Writing the
     * 256K COMMON entry over the whole-norflash entry first would leave the
     * XIP code region without an REE entry (and without memattr) in between,
     * stalling the board. */

    /* Phase 1: kernel-only regions. */
    PMP_KERNEL_ONLY_ENTRIES(PMP_SET_LOCKED)

    /* Entry 19: dynload DSO pool, ITCM 64KB @0x40000; must stay below the
     * itcm/bootrom entry (20). */
    set_pmp_entry(CSR_PMPADDR19, CSR_MEMATTR19, CSR_PMPCFG4, 3,
                  HI3322_DYNLOAD_POOL_BASE, HI3322_DYNLOAD_POOL_SIZE,
                  MEM_ATTR_NON_CACHEABLE, RWX_RW);

    /* Entries 16/21/22: dynamic box rodata/text/data slots (arch/risc-v/box/
     * los_box_pmp.c programs pmpaddr/pmpcfg on every box switch; 16+21 split
     * the box text slot at its midpoint). Preset only the memattr: code and
     * rodata in flash are cacheable, box data in DTCM is not. */
    set_memattr(CSR_MEMATTR16, MEM_ATTR_WB_RALLOCATE);
    set_memattr(CSR_MEMATTR21, MEM_ATTR_WB_RALLOCATE);
    set_memattr(CSR_MEMATTR22, MEM_ATTR_NON_CACHEABLE);
    set_pmp_cfg_byte(CSR_PMPCFG4, 0, 0);      /* 16: OFF until a box runs */
    set_pmp_cfg_byte(CSR_PMPCFG5, 1, 0);      /* 21: OFF until a box runs */
    set_pmp_cfg_byte(CSR_PMPCFG5, 2, 0);      /* 22: OFF until a box runs */

    /* ---- user-visible carve-outs (lower entry numbers: they win) ----
     * Order 23 -> 24 -> 18 is load-bearing. SSB leaves entry 24 as a locked
     * RWX, device-attribute 256MB region @0x20000000 spanning the whole
     * norflash window. While 18 still covers the kernel flash that stale
     * entry is shadowed; once 18 is narrowed to COMMON, 24 would become the
     * lowest match for the kernel XIP code, and a fetch with device
     * attributes stalls. So 24 is rewritten first, 18 last. */

    /* Entry 23: COMMON data 8K @0x10018000, non-cacheable. MML 0x1E: the
     * allocator / printf engine state is used by the kernel (M) and the boxes
     * (U) alike. */
    set_pmp_entry_unlocked(CSR_PMPADDR23, CSR_MEMATTR23, CSR_PMPCFG5, 3,
                           0x10018000, 0x00002000, MEM_ATTR_NON_CACHEABLE, RWX_WX);

    /* Entry 24: user read-only window 32K @0x10010000 (box globals + resource
     * pools): MML 0x1A = M RW / U R - the kernel writes g_curBoxId, g_sysMode
     * and the pools, user code only reads them. */
    set_pmp_entry_unlocked(CSR_PMPADDR24, CSR_MEMATTR24, CSR_PMPCFG6, 0,
                           0x10010000, 0x00008000, MEM_ATTR_NON_CACHEABLE, RWX_W);

    /* Entry 18: COMMON text 256K @0x26200000, cacheable. MML 0x9E =
     * M RX / U X: PRINTK runs this code in M-mode, box code calls it in
     * U-mode. From here on the kernel XIP region is covered by entry 25
     * alone. */
    set_pmp_entry(CSR_PMPADDR18, CSR_MEMATTR18, CSR_PMPCFG4, 2,
                  0x26200000, 0x00040000, MEM_ATTR_WB_RALLOCATE, RWX_WX);
#else
    /* Mirror hs-fbb's src/drivers/chips/3322/config/acore/normal/pmp_config.c
     * region table (REE app's pmp_init). hs-fbb configures entries 17-31
     * (skipping 16 which is reserved for SSB's ITCM startup vector, and 20/21
     * which are left at default). Entries 17/24/25 (PSRAM) are omitted
     * since hi3322 doesn't use PSRAM. All other entries match hs-fbb. */

    /* Entry 18: norflash 32MB @ 0x26000000, cacheable, R+X */
    set_pmp_entry(CSR_PMPADDR18, CSR_MEMATTR18, CSR_PMPCFG4, 2,
                  0x26000000, 0x02000000, MEM_ATTR_WB_RALLOCATE, RWX_RX);

    /* Entry 22: itcm + bootrom 512KB @ 0x0, non-cacheable, R+X */
    set_pmp_entry(CSR_PMPADDR22, CSR_MEMATTR22, CSR_PMPCFG5, 2,
                  0x00000000, 0x00080000, MEM_ATTR_NON_CACHEABLE, RWX_RX);

    /* Entry 23: dtcm 1MB @ 0x10000000, non-cacheable, R+W (the heap,
     * task stacks, etc. all live here — 0x10010000-0x1009FFFF) */
    set_pmp_entry(CSR_PMPADDR23, CSR_MEMATTR23, CSR_PMPCFG5, 3,
                  0x10000000, 0x00100000, MEM_ATTR_NON_CACHEABLE, RWX_RW);

    /* Entry 26: SFC control registers 8KB @ 0x28000000, device, R+W */
    set_pmp_entry(CSR_PMPADDR26, CSR_MEMATTR26, CSR_PMPCFG6, 2,
                  0x28000000, 0x00002000, MEM_ATTR_DEVICE, RWX_RW);

    /* Entry 27: L2M 4MB @ 0x20000000, non-cacheable, R+W */
    set_pmp_entry(CSR_PMPADDR27, CSR_MEMATTR27, CSR_PMPCFG6, 3,
                  0x20000000, 0x00400000, MEM_ATTR_NON_CACHEABLE, RWX_RW);

    /* Entry 28: soc registers 256MB @ 0x50000000, device, R+W */
    set_pmp_entry(CSR_PMPADDR28, CSR_MEMATTR28, CSR_PMPCFG7, 0,
                  0x50000000, 0x10000000, MEM_ATTR_DEVICE, RWX_RW);

    /* Entry 29: sharedram 64MB @ 0x80000000, non-cacheable, R+W */
    set_pmp_entry(CSR_PMPADDR29, CSR_MEMATTR29, CSR_PMPCFG7, 1,
                  0x80000000, 0x04000000, MEM_ATTR_NON_CACHEABLE, RWX_RW);

    /* Entry 30: CLIC registers 256MB @ 0xB0000000, device, R+W */
    set_pmp_entry(CSR_PMPADDR30, CSR_MEMATTR30, CSR_PMPCFG7, 2,
                  0xB0000000, 0x10000000, MEM_ATTR_DEVICE, RWX_RW);

    /* Entry 31: 16MB "background" RW region @ 0x22000000, non-cacheable.
     * Overwrites SSB's stale 0x9D (RX Locked) that could silently deny
     * writes if it overlapped any DTCM address. */
    set_pmp_entry(CSR_PMPADDR31, CSR_MEMATTR31, CSR_PMPCFG7, 3,
                  0x22000000, 0x01000000, MEM_ATTR_NON_CACHEABLE, RWX_RW);

    /* Entry 19: dynload DSO pool, ITCM 64KB @ 0x40000; must stay below entry 22. */
    set_pmp_entry(CSR_PMPADDR19, CSR_MEMATTR19, CSR_PMPCFG4, 3,
                  HI3322_DYNLOAD_POOL_BASE, HI3322_DYNLOAD_POOL_SIZE,
                  MEM_ATTR_NON_CACHEABLE, RWX_RW);
#endif /* LOSCFG_BOX */

    __asm__ volatile("fence" ::: "memory");
}

/* Loader hooks: flip entry 19 RW while loading, RX while loaded (W^X). */
UINT32 ArchDynloadPrepare(VOID)
{
    set_pmp_entry(CSR_PMPADDR19, CSR_MEMATTR19, CSR_PMPCFG4, 3,
                  HI3322_DYNLOAD_POOL_BASE, HI3322_DYNLOAD_POOL_SIZE,
                  MEM_ATTR_NON_CACHEABLE, RWX_RW);
    __asm__ volatile("fence" ::: "memory");
    return 0; /* LOS_OK */
}

UINT32 ArchDynloadFinish(UINTPTR codeAddrStart, UINTPTR codeAddrEnd,
                         UINTPTR dataAddrStart, UINTPTR dataAddrEnd)
{
    (VOID)codeAddrStart;
    (VOID)codeAddrEnd;
    (VOID)dataAddrStart;
    (VOID)dataAddrEnd;
    set_pmp_entry(CSR_PMPADDR19, CSR_MEMATTR19, CSR_PMPCFG4, 3,
                  HI3322_DYNLOAD_POOL_BASE, HI3322_DYNLOAD_POOL_SIZE,
                  MEM_ATTR_NON_CACHEABLE, RWX_RX);
    __asm__ volatile("fence" ::: "memory");
    return 0; /* LOS_OK */
}
