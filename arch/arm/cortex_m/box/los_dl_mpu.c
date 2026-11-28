/*
 * los_dl_mpu.c — dynload isolation protection regions (Cortex-M, ARMv7-M MPU).
 *
/*
 * Two MPU regions cover the two sub-ranges of an owner's whole-load memory
 * block (isolation design, dynload_isolation_design.md sections 2.3/3/5):
 *   CODE: text+rodata combined sub-range;   DATA: data sub-range. The
 * permission per region is decided on the kernel side (status-driven,
 * los_ld_memprot.c) and passed in here as (start, len, perm).
 *
 * Region numbers come from g_dlMemProtIdx so the board MPU layout can be
 * re-partitioned without touching the dynload core (current mapping {3, 7}).
 * The kernel/loader writes the load block through the PRIVDEFENA background
 * map (privileged), so the LOADING state only guards against user-mode
 * fetches of half-written code.
 */
#include "los_typedef.h"
#include "soc.h"                       /* core_cm4.h: MPU, __DSB/__ISB/__CLZ */
#include "los_ld_elflib.h"             /* LOS_ERRNO_LD_* */
#include "arch/dynload.h"              /* DlRegionType / ArchDlRegion* decls */

__attribute__((weak)) UINT32 ArchDynloadPrepare(VOID)
{
    return LOS_OK;
}

#if defined(LOSCFG_BOX) && defined(LOSCFG_KERNEL_DYNLOAD)
/* current mapping (board plan); the real partitioning will be adjusted later */
#define DL_MPU_REGION_CODE    3U
#define DL_MPU_REGION_DATA    7U

UINT8 g_dlMemProtIdx[DL_REGION_NUM] = {
    DL_MPU_REGION_CODE,
    DL_MPU_REGION_DATA,
};

/* RASR = XN(28) | AP(26:24) | TEX(21:19) S(18) C(17) B(16) | SIZE(5:1) | EN(0) */
#define DL_RASR_AP_RO_RO          (0x6UL << 24)               /* priv RO, user RO */
#define DL_RASR_AP_RW_RW          (0x3UL << 24)               /* priv RW, user RW */
#define DL_RASR_XN                (0x1UL << 28)               /* execute never */
#define DL_RASR_C_WT              (0x1UL << 17)               /* cacheable, write-through */
#define DL_RASR_CB_WBWA           ((0x1UL << 17) | (0x1UL << 16))   /* write-back / write-allocate */
#define DL_RASR_ENABLE            (0x1UL)

/* text+rodata, LOADED: RX (readable, executable, not writable) */
#define DL_RASR_TEXT_RX           (DL_RASR_AP_RO_RO | DL_RASR_C_WT)
/* LOADING text, and data in both states: RW, execute-never */
#define DL_RASR_RW_XN             (DL_RASR_AP_RW_RW | DL_RASR_XN | DL_RASR_CB_WBWA)

/* Encode RASR.SIZE for a 2^n region size (ARMv7-M minimum 32 bytes).
 * Returns 0 for a size that cannot be expressed (caller leaves the
 * region disabled - fail-safe instead of a wrongly-sized region). */
STATIC UINT32 MpuRegionSizeRasr(UINT32 size)
{
    UINT32 exp;

    if ((size < 32U) || ((size & (size - 1U)) != 0U)) {
        return 0;
    }
    exp = 31U - (UINT32)__CLZ(size);   /* log2(size), size is 2^n */
    return (exp - 1U) << 1U;           /* SIZE field lives at RASR[5:1] */
}

/*
 * Program ONE protection region (region selector + start + length +
 * permission); the status-driven code/data decision lives on the kernel
 * side (los_ld_memprot.c). A zero size or an unexpressible 2^n keeps the
 * region disabled - fail-safe instead of a wrongly-sized region.
 */
VOID ArchDlRegionConfig(DlRegionType region, UINTPTR start, UINT32 size, UINT32 perm)
{
    UINT32 sizeRasr = MpuRegionSizeRasr(size);
    UINT32 rasr = 0U;

    if (sizeRasr != 0U) {
        UINT32 attr = (perm == DL_PERM_RX) ? DL_RASR_TEXT_RX : DL_RASR_RW_XN;
        rasr = attr | sizeRasr | DL_RASR_ENABLE;
    }
    MPU->RNR = g_dlMemProtIdx[region];
    MPU->RBAR = start;
    MPU->RASR = rasr;
    __DSB();
    __ISB();
}

/*
 * Alignment rule for a region covering [start, start+len): 2^n size >= len
 * with the base aligned to it (ARMv7-M RASR encoding). Returns LOS_NOK when
 * the base is not aligned to the covering size; the caller then keeps the
 * range empty (the region stays disabled - fail-safe).
 */
UINT32 ArchDlRegionAlign(UINTPTR start, UINT32 len, UINTPTR *alignStart, UINT32 *alignSize)
{
    UINT32 size = 32U;   /* minimum ARMv7-M region size */

    if ((len == 0U) || (alignStart == NULL) || (alignSize == NULL)) {
        return LOS_ERRNO_LD_INVALID_ARG;
    }
    while (size < len) {
        size <<= 1U;
    }
    if ((start % size) != 0U) {
        return LOS_NOK;   /* base not aligned to the covering size */
    }
    *alignStart = start;
    *alignSize = size;
    return LOS_OK;
}

#endif /* LOSCFG_BOX && LOSCFG_KERNEL_DYNLOAD */
