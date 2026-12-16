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

#ifndef LOS_PERM_H
#define LOS_PERM_H

#include "los_base.h"
#include "los_typedef.h"

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

/**
 * @ingroup  los_perm
 * @brief Grant a box the access to a resource.
 *
 * @par Description:
 * This API is used to allow the box indicated by boxId to access the resource indicated by sId.
 * The caller must be the owner of the resource, and the resource must belong to a managed module.
 *
 * @attention
 * <ul>
 * <li>The box ID must be less than the maximum number of boxes, and must not be the owner of the resource.</li>
 * <li>The resource can not be accessed by the granted box until the access is granted.</li>
 * </ul>
 *
 * @param  sId   [IN] Type #UINT32 SId of the resource.
 * @param  boxId [IN] Type #UINT32 ID of the box to be granted.
 *
 * @retval #LOS_OK                        The access is granted successfully.
 * @retval #LOS_ERRNO_SEC_INVALID_BOXID   The box ID is invalid or is the owner of the resource.
 * @retval #LOS_ERRNO_SEC_INVALID_SID     The SId is invalid.
 * @retval #LOS_ERRNO_SEC_INVALID_PERM_OP The resource does not belong to a managed module.
 * @retval #LOS_ERRNO_SEC_PERM_DENIED     The current box is not the owner of the SId.
 * @par Dependency:
 * <ul><li>los_perm.h: the header file that contains the API declaration.</li></ul>
 * @see LOS_SIdDeGrant
 */
extern UINT32 LOS_SIdGrant(UINT32 sId, UINT32 boxId);

/**
 * @ingroup  los_perm
 * @brief Revoke the access of a box to a resource.
 *
 * @par Description:
 * This API is used to revoke the access of the box indicated by boxId to the resource indicated by sId.
 * The caller must be the owner of the resource, and the resource must belong to a managed module.
 *
 * @attention
 * <ul>
 * <li>The box ID must be less than the maximum number of boxes, and must not be the owner of the resource.</li>
 * <li>The box loses the access to the resource immediately, even if it is using the resource.</li>
 * </ul>
 *
 * @param  sId   [IN] Type #UINT32 SId of the resource.
 * @param  boxId [IN] Type #UINT32 ID of the box to be revoked.
 *
 * @retval #LOS_OK                        The access is revoked successfully.
 * @retval #LOS_ERRNO_SEC_INVALID_BOXID   The box ID is invalid or is the owner of the resource.
 * @retval #LOS_ERRNO_SEC_INVALID_SID     The SId is invalid.
 * @retval #LOS_ERRNO_SEC_INVALID_PERM_OP The resource does not belong to a managed module.
 * @retval #LOS_ERRNO_SEC_PERM_DENIED     The current box is not the owner of the SId.
 * @par Dependency:
 * <ul><li>los_perm.h: the header file that contains the API declaration.</li></ul>
 * @see LOS_SIdGrant
 */
extern UINT32 LOS_SIdDeGrant(UINT32 sId, UINT32 boxId);

/**
 * @ingroup  los_perm
 * @brief Check whether the current box has access to a resource.
 *
 * @par Description:
 * This API is used to check whether the box of the current task has been granted access to the
 * resource indicated by sId. The owner of the resource always has access to it.
 *
 * @attention
 * <ul>
 * <li>A kernel task is allowed to access any resource, so the check always passes for it.</li>
 * </ul>
 *
 * @param  sId [IN] Type #UINT32 SId of the resource.
 *
 * @retval #LOS_OK                      The current box has access to the resource.
 * @retval #LOS_NOK                     The current box does not have access to the resource.
 * @retval #LOS_ERRNO_SEC_INVALID_SID   The SId is invalid.
 * @retval #LOS_ERRNO_SEC_INVALID_BOXID The box ID in the SId is invalid.
 * @retval #LOS_ERRNO_SEC_RESOURCE_NONE No resource is bound to the SId.
 * @par Dependency:
 * <ul><li>los_perm.h: the header file that contains the API declaration.</li></ul>
 * @see LOS_SIdCheckBoxGranted
 */
extern UINT32 LOS_SIdCheckGranted(UINT32 sId);

/**
 * @ingroup  los_perm
 * @brief Check whether a box has access to a resource.
 *
 * @par Description:
 * This API is used to check whether the box indicated by boxId has been granted access to the
 * resource indicated by sId. The owner of the resource always has access to it.
 *
 * @attention
 * <ul>
 * <li>The current box must be the owner of the resource, otherwise the check fails.</li>
 * <li>The box ID must be less than the maximum number of boxes.</li>
 * </ul>
 *
 * @param  sId   [IN] Type #UINT32 SId of the resource.
 * @param  boxId [IN] Type #UINT32 ID of the box to be checked.
 *
 * @retval #LOS_OK                        The box has access to the resource.
 * @retval #LOS_NOK                       The box does not have access to the resource.
 * @retval #LOS_ERRNO_SEC_INVALID_BOXID   The box ID is invalid.
 * @retval #LOS_ERRNO_SEC_INVALID_SID     The SId is invalid.
 * @retval #LOS_ERRNO_SEC_PERM_DENIED     The current box is not the owner of the SId.
 * @retval #LOS_ERRNO_SEC_RESOURCE_NONE   No resource is bound to the SId.
 * @par Dependency:
 * <ul><li>los_perm.h: the header file that contains the API declaration.</li></ul>
 * @see LOS_SIdCheckGranted
 */
extern UINT32 LOS_SIdCheckBoxGranted(UINT32 sId, UINT32 boxId);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* LOS_PERM_H */
