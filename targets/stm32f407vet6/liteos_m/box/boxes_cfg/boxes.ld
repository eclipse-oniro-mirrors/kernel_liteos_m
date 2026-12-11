/*
 * Copyright (c) 2026-2026 Huawei Device Co., Ltd. All rights reserved.
 * 
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 * 
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 *    conditions and the following disclaimer.
 * 
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list
 *    of conditions and the following disclaimer in the documentation and/or other materials
 *    provided with the distribution.
 * 
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used
 *    to endorse or promote products derived from this software without specific prior written
 *    permission.
 * 
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
 * OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
 * OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
 * ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

/*
 * Box sections for the two demo boxes, linked as a second -T script from
 * board/BUILD.gn.
 *
 * Slot geometry (matches liteos.ld MEMORY and asm/memmap_config.h):
 *   box A: code 0x08020000 / 64K, data 0x20018000 / 16K (MPU R3/R4)
 *   box B: code 0x08030000 / 64K, data 0x2001C000 / 16K
 * Each RAM slot (.BOX_x_DATA + .BOX_x_BSS + .BOX_x_HEAP) fits one 16K MPU
 * region; the heap claims what data+bss leave.
 *
 * Selectors match every object whose file name contains "boxA"/"boxB"; box
 * objects must reach the link as individual .o files (GN source_set).
 * __boxA_/__boxB_ names are the contract of boxes_cfg/boxes_conf.h.
 */

SECTIONS
{
BOXA_DYNLOAD_TEXT_SIZE = 1K;
BOXA_DYNLOAD_DATA_SIZE = 1K;
BOXB_DYNLOAD_TEXT_SIZE = 1K;
BOXB_DYNLOAD_DATA_SIZE = 1K;

.BOX_A_TEXT : {
    __boxA_text_start = .;
    KEEP(*boxA*.o(.text* .text.*))
    __boxA_rodata_start = .;
    KEEP(*boxA*.o(.rodata* .rodata.*))
    . = ALIGN(0x4);
    __boxA_rodata_end = .;
    __boxA_text_end = .;
} > BOX_A_FLASH

ASSERT((__boxA_text_end - __boxA_text_start) <= LENGTH(BOX_A_FLASH),
       "boxA text+rodata exceeds its 64K flash slot")

.BOX_A_DATA : {
    __boxA_data_start = .;
    KEEP(*boxA*.o(.data* .data.*))
    KEEP(*boxA*.o(.boxA.data* .boxA.res*))
    KEEP(*test_box_usr.It_los_boxusr*.o(.data* .data.*))
    . = ALIGN(0x4);
} > BOX_A_RAM AT> KERNEL_FLASH
__boxA_data_load_start = LOADADDR(.BOX_A_DATA);
__boxA_data_load_size = SIZEOF(.BOX_A_DATA);
__boxA_data_load_end = __boxA_data_load_start + __boxA_data_load_size;

.BOX_A_BSS (NOLOAD) : {
    __boxA_bss_start = .;
    /* Only .boxA.bss*: a widened .boxA.* would drop initialized .boxA.data
     * content into this NOLOAD section. */
    KEEP(*boxA*.o(.bss* .bss.* COMMON .boxA.bss*))
    KEEP(*test_box_usr.It_los_boxusr*.o(.bss* .bss.* COMMON .boxA.bss*))
    . = ALIGN(0x4);
    __boxA_bss_end = .;
} > BOX_A_RAM
__boxA_bss_size = __boxA_bss_end - __boxA_bss_start;

.boxA.dynload.text (NOLOAD) : ALIGN(BOXA_DYNLOAD_TEXT_SIZE) {
    __boxA_dynload_text_start = .;
    . += BOXA_DYNLOAD_TEXT_SIZE;
    __boxA_dynload_text_end = .;
} > BOX_A_RAM
__boxA_dynload_text_size = __boxA_dynload_text_end - __boxA_dynload_text_start;
ASSERT((__boxA_dynload_text_size == BOXA_DYNLOAD_TEXT_SIZE),
       ".boxA.dynload.text overflow.")

.boxA.dynload.data (NOLOAD) : ALIGN(BOXA_DYNLOAD_DATA_SIZE) {
    __boxA_dynload_data_start = .;
    . += BOXA_DYNLOAD_DATA_SIZE;
    __boxA_dynload_data_end = .;
} > BOX_A_RAM
__boxA_dynload_data_size = __boxA_dynload_data_end - __boxA_dynload_data_start;
ASSERT((__boxA_dynload_data_size == BOXA_DYNLOAD_DATA_SIZE),
       ".boxA.dynload.data overflow.")

.BOX_A_HEAP (NOLOAD) : ALIGN(0x4) {
    __boxA_heap_start = .;
    . = ORIGIN(BOX_A_RAM) + LENGTH(BOX_A_RAM);
    __boxA_heap_end = .;
    __boxA_data_end = .;
} > BOX_A_RAM
__boxA_heap_size = __boxA_heap_end - __boxA_heap_start;
__boxA_data_sec_size = __boxA_data_end - __boxA_data_start;

ASSERT((__boxA_data_sec_size <= LENGTH(BOX_A_RAM)),
       "boxA data+bss+heap exceeds its 32K RAM slot")

.BOX_B_TEXT : {
    __boxB_text_start = .;
    KEEP(*boxB*.o(.text* .text.*))
    __boxB_rodata_start = .;
    KEEP(*boxB*.o(.rodata* .rodata.*))
    . = ALIGN(0x4);
    __boxB_rodata_end = .;
    __boxB_text_end = .;
} > BOX_B_FLASH

ASSERT((__boxB_text_end - __boxB_text_start) <= LENGTH(BOX_B_FLASH),
       "boxB text+rodata exceeds its 64K flash slot")

.BOX_B_DATA : {
    __boxB_data_start = .;
    KEEP(*boxB*.o(.data* .data.*))
    KEEP(*boxB*.o(.boxB.data* .boxB.res*))
    . = ALIGN(0x4);
} > BOX_B_RAM AT> KERNEL_FLASH
__boxB_data_load_start = LOADADDR(.BOX_B_DATA);
__boxB_data_load_size = SIZEOF(.BOX_B_DATA);
__boxB_data_load_end = __boxB_data_load_start + __boxB_data_load_size;

.BOX_B_BSS (NOLOAD) : {
    __boxB_bss_start = .;
    KEEP(*boxB*.o(.bss* .bss.* COMMON .boxB.bss*))
    . = ALIGN(0x4);
    __boxB_bss_end = .;
} > BOX_B_RAM
__boxB_bss_size = __boxB_bss_end - __boxB_bss_start;

.boxB.dynload.text (NOLOAD) : ALIGN(BOXB_DYNLOAD_TEXT_SIZE) {
    __boxB_dynload_text_start = .;
    . += BOXB_DYNLOAD_TEXT_SIZE;
    __boxB_dynload_text_end = .;
} > BOX_B_RAM
__boxB_dynload_text_size = __boxB_dynload_text_end - __boxB_dynload_text_start;
ASSERT((__boxB_dynload_text_size == BOXB_DYNLOAD_TEXT_SIZE),
       ".boxB.dynload.text overflow.")

.boxB.dynload.data (NOLOAD) : ALIGN(BOXB_DYNLOAD_DATA_SIZE) {
    __boxB_dynload_data_start = .;
    . += BOXB_DYNLOAD_DATA_SIZE;
    __boxB_dynload_data_end = .;
} > BOX_B_RAM
__boxB_dynload_data_size = __boxB_dynload_data_end - __boxB_dynload_data_start;
ASSERT((__boxB_dynload_data_size == BOXB_DYNLOAD_DATA_SIZE),
       ".boxB.dynload.data overflow.")

.BOX_B_HEAP (NOLOAD) : ALIGN(0x4) {
    __boxB_heap_start = .;
    . = ORIGIN(BOX_B_RAM) + LENGTH(BOX_B_RAM);
    __boxB_heap_end = .;
    __boxB_data_end = .;
} > BOX_B_RAM
__boxB_heap_size = __boxB_heap_end - __boxB_heap_start;
__boxB_data_sec_size = __boxB_data_end - __boxB_data_start;

ASSERT((__boxB_data_sec_size <= LENGTH(BOX_B_RAM)),
       "boxB data+bss+heap exceeds its 32K RAM slot")
}
