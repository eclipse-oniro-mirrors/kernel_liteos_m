/*
 * 虚拟摄像头构建用的 mbedtls 配置。
 *
 * OpenHarmony 副本的默认配置（include/mbedtls/mbedtls_config.h）把
 * MBEDTLS_CCM_C 注释掉了，而设备侧 SDK 的加密适配层（adapter/crypto/mbedtls/
 * iotc_aes.c 的 AES-CCM 路径）要用 CCM，链接期会缺 mbedtls_ccm_* 符号。
 * 官方 OpenHarmony 构建是按目标另给 MBEDTLS_CONFIG_FILE（如 config_liteos_a.h
 * 或 config_rsa_aes_cbc.h）的；这里同样用自定义配置文件：先打开 CCM，再原样
 * 包含默认配置，其余不增不减。
 *
 * 经 -DMBEDTLS_CONFIG_FILE='"vc_mbedtls_config.h"' 传给 mbedtls 三个库目标
 * 和设备侧 SDK 目标，保证两边头文件视角一致。
 */
#ifndef VC_MBEDTLS_CONFIG_H
#define VC_MBEDTLS_CONFIG_H

#define MBEDTLS_CCM_C
#include "mbedtls/mbedtls_config.h"

#endif /* VC_MBEDTLS_CONFIG_H */
