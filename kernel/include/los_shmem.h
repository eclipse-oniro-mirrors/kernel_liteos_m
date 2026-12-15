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


#ifndef LOS_SHMEM_H
#define LOS_SHMEM_H

#include "los_base.h"
#include "los_typedef.h"

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

/**
 * @ingroup los_shmem
 * Flag that indicates the access mode of the shared memory.
 *
 * Other boxes may attach the shared memory, so LOS_ShmAttach is allowed for them.
 */
#define LOS_SHM_ACCESS_ATTACH 1UL

/**
 * @ingroup los_shmem
 * Flag that indicates the access mode of the shared memory.
 *
 * Other boxes may not attach the shared memory, so LOS_ShmAttach is refused for them.
 */
#define LOS_SHM_ACCESS_DETACH 2UL

/**
 * @ingroup los_shmem
 * Shared memory error code: The API is called in an interrupt.
 *
 * Value: 0x02003300
 *
 * Solution: Do not call the shared memory APIs in an interrupt.
 */
#define LOS_ERRNO_SHMEM_IRQ_ILLEGAL   LOS_ERRNO_OS_ERROR(LOS_MOD_SHMEM, 0x00)

/**
 * @ingroup los_shmem
 * Shared memory error code: The API is called by a kernel task.
 *
 * Value: 0x02003301
 *
 * Solution: Call the shared memory APIs from a box task.
 */
#define LOS_ERRNO_SHMEM_IN_KERNEL     LOS_ERRNO_OS_ERROR(LOS_MOD_SHMEM, 0x01)

/**
 * @ingroup los_shmem
 * Shared memory error code: Invalid address.
 *
 * Value: 0x02003302
 *
 * Solution: Check the address, it must point to writable memory of the current box.
 */
#define LOS_ERRNO_SHMEM_INVALID_ADDR  LOS_ERRNO_OS_ERROR(LOS_MOD_SHMEM, 0x02)

/**
 * @ingroup los_shmem
 * Shared memory error code: The SId module of the shared memory fails to be initialized.
 *
 * Value: 0x02003303
 *
 * Solution: Check the entity list, the list length and the box ID passed to the initialization.
 */
#define LOS_ERRNO_SHM_INIT_SID        LOS_ERRNO_OS_ERROR(LOS_MOD_SHMEM, 0x03)

/**
 * @ingroup los_shmem
 * Shared memory error code: The access flag to be set is the same with the current one.
 *
 * Value: 0x02003304
 *
 * Solution: Check the access flag, no need to set it again.
 */
#define LOS_ERRNO_SHMEM_SAME_WITH_SET LOS_ERRNO_OS_ERROR(LOS_MOD_SHMEM, 0x04)

/**
 * @ingroup los_shmem
 * Shared memory error code: Invalid parameter.
 *
 * Value: 0x02003305
 *
 * Solution: Check the parameter, the access flag must be LOS_SHM_ACCESS_ATTACH or LOS_SHM_ACCESS_DETACH.
 */
#define LOS_ERRNO_SHMEM_INVALID_PARAM LOS_ERRNO_OS_ERROR(LOS_MOD_SHMEM, 0x05)

/**
 * @ingroup los_shmem
 * Shared memory error code: The access flag is changed by a box other than the one that set it.
 *
 * Value: 0x02003306
 *
 * Solution: Detach the shared memory by the box that set LOS_SHM_ACCESS_ATTACH before attaching it again.
 */
#define LOS_ERRNO_SHMEM_INVALID_CALL  LOS_ERRNO_OS_ERROR(LOS_MOD_SHMEM, 0x06)

/**
 * @ingroup los_shmem
 * Shared memory error code: The shared memory is in use.
 *
 * Value: 0x02003307
 *
 * Solution: Detach the shared memory from every task that maps it, then try again.
 */
#define LOS_ERRNO_SHMEM_IN_USING      LOS_ERRNO_OS_ERROR(LOS_MOD_SHMEM, 0x07)

/**
 * @ingroup los_shmem
 * Shared memory error code: The shared memory fails to be freed.
 *
 * Value: 0x02003308
 *
 * Solution: Check the heap of the box that created the shared memory.
 */
#define LOS_ERRNO_SHMEM_FREE_ERR      LOS_ERRNO_OS_ERROR(LOS_MOD_SHMEM, 0x08)

/**
 * @ingroup los_shmem
 * Shared memory error code: The SId object of the shared memory fails to be deleted.
 *
 * Value: 0x02003309
 *
 * Solution: Check the SId, it must be a valid shared memory SId owned by the current box.
 */
#define LOS_ERRNO_SHM_DEL_SID_OBJ     LOS_ERRNO_OS_ERROR(LOS_MOD_SHMEM, 0x09)

/**
 * @ingroup  los_shmem
 * @brief Create a shared memory.
 *
 * @par Description:
 * This API is used to create a shared memory in the heap of the current box, zero-filled.
 * The memory is identified by the SId written to sId. If sId points to a valid shared
 * memory SId of the current box on entry, that SId is reused, otherwise a new one is generated.
 *
 * @attention
 * <ul>
 * <li>This API can be called by a box task only, not in an interrupt or by a kernel task.</li>
 * <li>The shared memory is owned by the current box. Access for other boxes is refused until the
 * owner calls LOS_SIdGrant for the SId.</li>
 * <li>sId and shmSize must point to the writable data area or the stack of the current task.</li>
 * </ul>
 *
 * @param  sId     [IN/OUT] Type #UINT32 * Pointer to the SId of the shared memory.
 * @param  shmSize [IN/OUT] Type #UINT32 * Pointer to the size of the shared memory. The size is
 * aligned up before allocation, and the aligned size is written back.
 *
 * @retval NULL   Failed to create the shared memory.
 * @retval Others The start address of the shared memory.
 * @par Dependency:
 * <ul><li>los_shmem.h: the header file that contains the API declaration.</li></ul>
 * @see LOS_ShmDelete
 */
extern VOID *LOS_ShmCreate(UINT32 *sId, UINT32 *shmSize);

/**
 * @ingroup  los_shmem
 * @brief Get the start address of a shared memory.
 *
 * @par Description:
 * This API is used to get the start address and the size of the shared memory indicated by sId.
 * The current box must own the SId or have been granted access to it.
 *
 * @attention
 * <ul>
 * <li>This API can be called by a box task only, not in an interrupt or by a kernel task.</li>
 * <li>shmSize must point to the writable data area or the stack of the current task.</li>
 * <li>The address is valid only while the shared memory exists and must be mapped by LOS_ShmAttach
 * before it is accessed.</li>
 * </ul>
 *
 * @param  sId     [IN]  Type #UINT32 SId of the shared memory.
 * @param  shmSize [OUT] Type #UINT32 * Pointer to the size of the shared memory.
 *
 * @retval NULL   Failed to get the shared memory.
 * @retval Others The start address of the shared memory.
 * @par Dependency:
 * <ul><li>los_shmem.h: the header file that contains the API declaration.</li></ul>
 * @see LOS_ShmCreate
 */
extern VOID *LOS_ShmGet(UINT32 sId, UINT32 *shmSize);

/**
 * @ingroup  los_shmem
 * @brief Set the access flag of a shared memory.
 *
 * @par Description:
 * This API is used to allow or refuse other boxes to attach the shared memory indicated by sId.
 *
 * @attention
 * <ul>
 * <li>This API can be called by a box task only, not in an interrupt or by a kernel task.</li>
 * <li>The access flag can be changed to LOS_SHM_ACCESS_DETACH only by the box that set
 * LOS_SHM_ACCESS_ATTACH.</li>
 * <li>Setting the flag does not detach tasks that already map the shared memory.</li>
 * </ul>
 *
 * @param  sId        [IN] Type #UINT32 SId of the shared memory.
 * @param  accessFlag [IN] Type #UINT32 Access flag of the shared memory, LOS_SHM_ACCESS_ATTACH or
 * LOS_SHM_ACCESS_DETACH.
 *
 * @retval #LOS_OK                          The access flag is set successfully.
 * @retval #LOS_ERRNO_SHMEM_IRQ_ILLEGAL     The API is called in an interrupt.
 * @retval #LOS_ERRNO_SHMEM_IN_KERNEL       The API is called by a kernel task.
 * @retval #LOS_ERRNO_SHMEM_INVALID_PARAM   The access flag is invalid.
 * @retval #LOS_ERRNO_SHMEM_SAME_WITH_SET   The access flag is the same with the current one.
 * @retval #LOS_ERRNO_SHMEM_INVALID_CALL    The access flag is changed by a box other than the one that set it.
 * @retval #LOS_ERRNO_SEC_INVALID_SID       The SId is invalid or is not a shared memory SId.
 * @retval #LOS_ERRNO_SEC_INVALID_BOXID     The box ID in the SId is invalid.
 * @retval #LOS_ERRNO_SEC_RESOURCE_NONE     No shared memory is bound to the SId.
 * @retval #LOS_ERRNO_SEC_PERM_DENIED       The current box does not own the SId and has not been granted access to it.
 * @par Dependency:
 * <ul><li>los_shmem.h: the header file that contains the API declaration.</li></ul>
 * @see LOS_ShmAttach
 */
extern UINT32 LOS_ShmSetAccessFlag(UINT32 sId, UINT32 accessFlag);

/**
 * @ingroup  los_shmem
 * @brief Attach the shared memory to the current task.
 *
 * @par Description:
 * This API is used to map the shared memory indicated by sId into the address space of the
 * current task, so that the task can access the memory directly.
 *
 * @attention
 * <ul>
 * <li>This API can be called by a box task only, not in an interrupt or by a kernel task.</li>
 * <li>A task maps at most one shared memory at a time. Call LOS_ShmDetach before attaching another one.</li>
 * <li>The box of the current task must own the SId, have been granted access to it, or the access
 * flag of the shared memory must be LOS_SHM_ACCESS_ATTACH.</li>
 * </ul>
 *
 * @param  sId [IN] Type #UINT32 SId of the shared memory.
 *
 * @retval #LOS_OK                          The shared memory is attached successfully.
 * @retval #LOS_ERRNO_SHMEM_IRQ_ILLEGAL     The API is called in an interrupt.
 * @retval #LOS_ERRNO_SHMEM_IN_KERNEL       The API is called by a kernel task.
 * @retval #LOS_ERRNO_SHMEM_IN_USING        The current task has mapped another shared memory.
 * @retval #LOS_ERRNO_SEC_INVALID_SID       The SId is invalid or is not a shared memory SId.
 * @retval #LOS_ERRNO_SEC_INVALID_BOXID     The box ID in the SId is invalid.
 * @retval #LOS_ERRNO_SEC_RESOURCE_NONE     No shared memory is bound to the SId.
 * @retval #LOS_ERRNO_SEC_PERM_DENIED       The current box does not own the SId and has not been granted access to it.
 * @par Dependency:
 * <ul><li>los_shmem.h: the header file that contains the API declaration.</li></ul>
 * @see LOS_ShmDetach
 */
extern UINT32 LOS_ShmAttach(UINT32 sId);

/**
 * @ingroup  los_shmem
 * @brief Detach the shared memory from the current task.
 *
 * @par Description:
 * This API is used to unmap the shared memory from the address space of the current task.
 * The shared memory itself is kept, other tasks mapping it are not affected.
 *
 * @attention
 * <ul>
 * <li>This API can be called by a box task only, not in an interrupt or by a kernel task.</li>
 * <li>The current task must have attached a shared memory, otherwise an error is returned.</li>
 * </ul>
 *
 * @param  None.
 *
 * @retval #LOS_OK                          The shared memory is detached successfully.
 * @retval #LOS_ERRNO_SHMEM_IRQ_ILLEGAL     The API is called in an interrupt.
 * @retval #LOS_ERRNO_SHMEM_IN_KERNEL       The API is called by a kernel task.
 * @retval #LOS_ERRNO_SHMEM_INVALID_CALL    The current task does not map any shared memory.
 * @retval #LOS_ERRNO_SEC_INVALID_SID       The SId mapped by the current task is invalid.
 * @retval #LOS_ERRNO_SEC_INVALID_BOXID     The box ID in the mapped SId is invalid.
 * @retval #LOS_ERRNO_SEC_RESOURCE_NONE     No shared memory is bound to the mapped SId.
 * @retval #LOS_ERRNO_SEC_PERM_DENIED       The current box has no access to the mapped shared memory.
 * @par Dependency:
 * <ul><li>los_shmem.h: the header file that contains the API declaration.</li></ul>
 * @see LOS_ShmAttach
 */
extern UINT32 LOS_ShmDetach(VOID);

/**
 * @ingroup  los_shmem
 * @brief Delete a shared memory.
 *
 * @par Description:
 * This API is used to release the shared memory indicated by sId and free it back to the heap
 * of the box that created it. The SId becomes invalid after deletion.
 *
 * @attention
 * <ul>
 * <li>This API can be called by a box task only, not in an interrupt or by a kernel task.</li>
 * <li>Only the box that owns the SId can delete the shared memory.</li>
 * <li>The shared memory must not be in use, no task may map it and its access flag must not be
 * LOS_SHM_ACCESS_ATTACH.</li>
 * </ul>
 *
 * @param  sId [IN] Type #UINT32 SId of the shared memory.
 *
 * @retval #LOS_OK                          The shared memory is deleted successfully.
 * @retval #LOS_ERRNO_SHMEM_IRQ_ILLEGAL     The API is called in an interrupt.
 * @retval #LOS_ERRNO_SHMEM_IN_KERNEL       The API is called by a kernel task.
 * @retval #LOS_ERRNO_SHMEM_IN_USING        The shared memory is in use.
 * @retval #LOS_ERRNO_SHMEM_FREE_ERR        The shared memory fails to be freed.
 * @retval #LOS_ERRNO_SHM_DEL_SID_OBJ       The SId object fails to be deleted.
 * @retval #LOS_ERRNO_SEC_INVALID_SID       The SId is invalid or is not a shared memory SId.
 * @retval #LOS_ERRNO_SEC_INVALID_BOXID     The box ID in the SId is invalid.
 * @retval #LOS_ERRNO_SEC_RESOURCE_NONE     No shared memory is bound to the SId.
 * @retval #LOS_ERRNO_SEC_PERM_DENIED       The current box is not the owner of the SId.
 * @par Dependency:
 * <ul><li>los_shmem.h: the header file that contains the API declaration.</li></ul>
 * @see LOS_ShmCreate
 */
extern UINT32 LOS_ShmDelete(UINT32 sId);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* LOS_SHMEM_H */
