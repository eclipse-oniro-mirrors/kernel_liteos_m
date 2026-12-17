/*
 * Copyright (c) 2026 Huawei Device Co., Ltd.
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

/*
 * Box sections for the two hispark_hiditing demo boxes, linked as the second
 * -T script after board.ld (board/BUILD.gn).
 *
 * Slot geometry (matches board.ld.in MEMORY and boxes_conf.h):
 *   box A: code 0x26240000 / 128K, data 0x10020000 / 32K
 *   box B: code 0x26280000 / 128K, data 0x10028000 / 32K
 *
 * RISC-V PMP difference to the cortex_m boxes.ld: the arch/risc-v/box
 * dispatcher (los_box_pmp.c) derives the NAPOT regions from
 * [boxTextStartAddr, boxTextEndAddr), so the text range must span the WHOLE
 * slot (a power of two) - not just the used text, as on ARM where the MPU
 * size comes from a fixed RASR. Under mseccfg.MML=1 the code byte
 * 0x9E is EXECUTE-ONLY for U-mode, so the
 * dispatcher splits the slot at its midpoint: lower half = code (entry 21,
 * 0x9E), upper half = rodata (entry 16, 0x9F: U R / M R). This script pads
 * .rodata to the midpoint; the linker asserts below keep each half in bound.
 *
 * Selectors match every object whose file name contains "boxA"/"boxB"; box
 * objects must reach the link as individual .o files (GN source_set).
 * __boxA_/__boxB_ names are the contract of boxes_conf.h.
 */

SECTIONS
{
.BOX_A_TEXT : ALIGN(8) {
    __boxA_text_start = ORIGIN(BOX_A_FLASH);
    __boxA_code_start = .;
    KEEP(*boxA*.o(.text* .text.*))
    KEEP(*test_box_usr.It_los_boxusr*.o(.text* .text.*))
    . = ALIGN(8);
    __boxA_code_end = .;
} > BOX_A_FLASH
/* Rodata: upper half of the slot (own PMP entry, U-mode readable). */
.BOX_A_RODATA ORIGIN(BOX_A_FLASH) + LENGTH(BOX_A_FLASH) / 2 : {
    __boxA_rodata_start = .;
    KEEP(*boxA*.o(.rodata* .rodata.*))
    /* usr cases (test_box_usr.It_los_boxusr_*.o): code below, rodata here,
     * data/bss in the boxA RAM slot. */
    KEEP(*test_box_usr.It_los_boxusr*.o(.rodata* .rodata.*))
    . = ALIGN(8);
    __boxA_rodata_end = .;
} > BOX_A_FLASH
/* Slot end (not code end): the PMP NAPOT range the dispatcher programs. */
__boxA_text_end = ORIGIN(BOX_A_FLASH) + LENGTH(BOX_A_FLASH);
ASSERT(__boxA_code_end <= (ORIGIN(BOX_A_FLASH) + LENGTH(BOX_A_FLASH) / 2),
       "boxA code exceeds the lower (code) half of its 128K flash slot")
ASSERT((__boxA_rodata_end - __boxA_rodata_start) <= (LENGTH(BOX_A_FLASH) / 2),
       "boxA rodata exceeds the upper (rodata) half of its 128K flash slot")

.BOX_A_DATA : ALIGN(8) {
    __boxA_data_start = .;
    KEEP(*boxA*.o(.data* .data.* .sdata* .sdata.*))
    /* usr cases (It_los_boxusr_*): code goes to COMMON_TEXT (board.ld.in),
     * data/bss stay in the boxA slot. */
    KEEP(*test_box_usr.It_los_boxusr*.o(.data* .data.* .sdata* .sdata.*))
    KEEP(*boxA*.o(.boxA.data* .boxA.res*))
    . = ALIGN(8);
} > BOX_A_RAM AT> BOX_A_FLASH
__boxA_data_load_start = LOADADDR(.BOX_A_DATA);
__boxA_data_load_size = SIZEOF(.BOX_A_DATA);
__boxA_data_load_end = __boxA_data_load_start + __boxA_data_load_size;

.BOX_A_BSS (NOLOAD) : ALIGN(8) {
    __boxA_bss_start = .;
    /* Only .boxA.bss*: a widened .boxA.* would drop initialized .boxA.data
     * content into this NOLOAD section. */
    KEEP(*boxA*.o(.bss* .bss.* .sbss* .sbss.* .scommon COMMON .boxA.bss*))
    KEEP(*test_box_usr.It_los_boxusr*.o(.bss* .bss.* .sbss* .sbss.* COMMON))
    . = ALIGN(8);
    __boxA_bss_end = .;
} > BOX_A_RAM
__boxA_bss_size = __boxA_bss_end - __boxA_bss_start;

.BOX_A_HEAP (NOLOAD) : ALIGN(8) {
    __boxA_heap_start = .;
    . = ORIGIN(BOX_A_RAM) + LENGTH(BOX_A_RAM);
    __boxA_heap_end = .;
    __boxA_data_end = .;
} > BOX_A_RAM
__boxA_heap_size = __boxA_heap_end - __boxA_heap_start;
__boxA_data_sec_size = __boxA_data_end - __boxA_data_start;

ASSERT((__boxA_bss_end - __boxA_data_start) <= LENGTH(BOX_A_RAM),
       "boxA data+bss exceeds its 32K RAM slot (no heap left)")

.BOX_B_TEXT : ALIGN(8) {
    __boxB_text_start = ORIGIN(BOX_B_FLASH);
    __boxB_code_start = .;
    KEEP(*boxB*.o(.text* .text.*))
    . = ALIGN(8);
    __boxB_code_end = .;
} > BOX_B_FLASH
/* Rodata: upper half of the slot (own PMP entry, U-mode readable). */
.BOX_B_RODATA ORIGIN(BOX_B_FLASH) + LENGTH(BOX_B_FLASH) / 2 : {
    __boxB_rodata_start = .;
    KEEP(*boxB*.o(.rodata* .rodata.*))
    . = ALIGN(8);
    __boxB_rodata_end = .;
} > BOX_B_FLASH
__boxB_text_end = ORIGIN(BOX_B_FLASH) + LENGTH(BOX_B_FLASH);
ASSERT(__boxB_code_end <= (ORIGIN(BOX_B_FLASH) + LENGTH(BOX_B_FLASH) / 2),
       "boxB code exceeds the lower (code) half of its 128K flash slot")
ASSERT((__boxB_rodata_end - __boxB_rodata_start) <= (LENGTH(BOX_B_FLASH) / 2),
       "boxB rodata exceeds the upper (rodata) half of its 128K flash slot")

.BOX_B_DATA : ALIGN(8) {
    __boxB_data_start = .;
    KEEP(*boxB*.o(.data* .data.* .sdata* .sdata.*))
    KEEP(*boxB*.o(.boxB.data* .boxB.res*))
    . = ALIGN(8);
} > BOX_B_RAM AT> BOX_B_FLASH
__boxB_data_load_start = LOADADDR(.BOX_B_DATA);
__boxB_data_load_size = SIZEOF(.BOX_B_DATA);
__boxB_data_load_end = __boxB_data_load_start + __boxB_data_load_size;

.BOX_B_BSS (NOLOAD) : ALIGN(8) {
    __boxB_bss_start = .;
    KEEP(*boxB*.o(.bss* .bss.* .sbss* .sbss.* .scommon COMMON .boxB.bss*))
    . = ALIGN(8);
    __boxB_bss_end = .;
} > BOX_B_RAM
__boxB_bss_size = __boxB_bss_end - __boxB_bss_start;

.BOX_B_HEAP (NOLOAD) : ALIGN(8) {
    __boxB_heap_start = .;
    . = ORIGIN(BOX_B_RAM) + LENGTH(BOX_B_RAM);
    __boxB_heap_end = .;
    __boxB_data_end = .;
} > BOX_B_RAM
__boxB_heap_size = __boxB_heap_end - __boxB_heap_start;
__boxB_data_sec_size = __boxB_data_end - __boxB_data_start;

ASSERT((__boxB_bss_end - __boxB_data_start) <= LENGTH(BOX_B_RAM),
       "boxB data+bss exceeds its 32K RAM slot (no heap left)")
}
