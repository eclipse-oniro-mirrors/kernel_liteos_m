/*
 * 虚拟摄像头：把 OneConnect 官方设备侧组件当「Wi-Fi 单模瘦设备」跑在
 * Linux（WSL）上的最小程序。结构与官方样例
 * applications_sample_iot_connect_samples/wifi/liteos/ws63/iotc_oh_demo_wifi.c
 * 保持一致，差异只在：
 *   1. 设备身份（序列号、产品标识、名称等）改为运行时配置（命令行/环境变量）；
 *   2. SDK 持久化数据目录可配置，两个实例可以并排运行；
 *   3. 不进入 softap 配网模式（netcfg 保持 NONE，桌面程序无配网场景）；
 *   4. 另起一个线程提供取图接口（snapshot_server.c），与协议无关。
 *
 * 配网 PIN 与 AC KEY 的默认值取官方样例值（"01234567"），可经 --pin 覆盖。
 */
#include <errno.h>
#include <getopt.h>
#include <pthread.h>
#include <signal.h>
#include <stdbool.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>

#include "cJSON.h"
#include "iotc_oh_device.h"
#include "iotc_oh_sdk.h"
#include "iotc_oh_wifi.h"
#include "iotc_prof_def.h"
#include "securec.h"
#include "snapshot_server.h"

#define VC_LOG(...)                                       \
    do {                                                  \
        printf("virtual_camera[%s:%u] ", __func__, __LINE__); \
        printf(__VA_ARGS__);                              \
        printf("\n");                                     \
    } while (0)

/* 各字段的长度上限取自 interfaces/kits/oh_connect/iotc_oh_device.h 的
 * IOTC_OH_* 常量：本地按「上限 + 1 字节结尾 NUL」开缓冲，超长的值在
 * 配置加载阶段就报错，不用等 SDK 在 IotcOhSetOption 里拒绝 */
#define VC_SN_MAX_LEN (IOTC_OH_SN_STR_MAX_LEN + 1)
#define VC_PROD_ID_MAX_LEN (IOTC_OH_PRO_ID_STR_LEN + 1)
#define VC_NAME_MAX_LEN (IOTC_OH_DEV_NAME_STR_MAX_LEN + 1)
#define VC_DEV_TYPE_ID_MAX_LEN (IOTC_OH_DEV_TYPE_ID_STR_LEN + 1)
#define VC_PIN_MAX_LEN 32
#define VC_DATA_DIR_MAX_LEN 512
#define VC_BIND_IP_MAX_LEN 64

/* 默认身份：取官方样例的形态（prodId/manuId/devTypeId 用样例值），sn 改为本
 * 项目可区分的默认值；真实取值以运行时配置为准 */
#define VC_DEFAULT_SN "VC-2026-000001"
#define VC_DEFAULT_PROD_ID "00414"
#define VC_DEFAULT_NAME "虚拟摄像头"
#define VC_DEFAULT_DEV_TYPE_ID "1414"
#define VC_DEFAULT_PIN "01234567" /* 官方样例配网 PIN */
#define VC_DEFAULT_DATA_DIR "/tmp/virtual_camera/iotc"
/* 取图接口默认监听回环地址 127.0.0.3（与桥访问虚拟摄像头用的地址一致）：它不校验请求方
 * （见 snapshot_server.c），不暴露到局域网。WSL 镜像模式下，绑定在 127.0.0.1 或 0.0.0.0
 * 上的监听会同时占住 Windows 一侧的同一个端口，Windows 上的局域网中转就监听不了 8080；
 * 绑定在 127.0.0.3 上则只在 WSL 内可见，中转经桥（vc_bridge.py）转进来。要让局域网里的
 * 控制中枢直接访问时，用 --snapshot-bind 指定网卡地址 */
#define VC_DEFAULT_SNAPSHOT_BIND "127.0.0.3"

/* 官方样例的 AC KEY（48 字节）。本项目不部署云平台，该值只在连云路径用到 */
static const uint8_t VC_DEFAULT_AC_KEY[IOTC_AC_KEY_LEN] = {
    0x49, 0x3F, 0x45, 0x4A, 0x3A, 0x72, 0x38, 0x7B, 0x36, 0x32, 0x50, 0x3C,
    0x49, 0x39, 0x62, 0x38, 0x72, 0xCB, 0x6D, 0xC5, 0xAE, 0xE5, 0x4A, 0x82,
    0xD3, 0xE5, 0x6D, 0xF5, 0x36, 0x82, 0x62, 0xEB, 0x89, 0x30, 0x6C, 0x88,
    0x32, 0x56, 0x23, 0xFD, 0xB8, 0x67, 0x90, 0xA7, 0x7B, 0x61, 0x1E, 0xAE
};

typedef struct {
    char sn[VC_SN_MAX_LEN];
    char prodId[VC_PROD_ID_MAX_LEN];
    char name[VC_NAME_MAX_LEN];
    char devTypeId[VC_DEV_TYPE_ID_MAX_LEN];
    char pin[VC_PIN_MAX_LEN];
    char dataDir[VC_DATA_DIR_MAX_LEN];
    uint32_t logLevel;
    char snapshotBind[VC_BIND_IP_MAX_LEN];
} VcConfig;

static VcConfig g_config;
static bool g_switchState = false;

/* SDK 要求 devInfo 的各字符串在整个生命周期内有效，因此放在静态区 */
static IotcDeviceInfo g_devInfo = {
    .sn = g_config.sn,
    .prodId = g_config.prodId,
    .subProdId = "",
    .model = "HOVCAM-01",
    .devTypeId = g_config.devTypeId,
    .devTypeName = "Camera",
    .manuId = "116",
    .manuName = "OneConnectVirtual",
    .devName = g_config.name,
    .fwv = "1.0.0",
    .hwv = "1.0.0",
    .swv = "1.0.0",
    .protType = IOTC_PROT_TYPE_WIFI,
};

/* 物模型服务列表：官方样例的 switch 服务（Get/Put 占位）+「有人经过」事件
 * 服务 cust.detection +「解除配对」命令服务 cust.unpair +「语音」服务
 * cust.voice。事件服务的线形状契约见 docs/contracts/person-passed-event.md、
 * docs/contracts/wake-event.md（均两项目共用），解除配对命令契约见
 * docs/contracts/unpair-command.md，本文件是这些契约的设备侧参考实现。 */
static const IotcServiceInfo g_svcInfo[] = {
    {"switch", "switch"},
    {"cust.detection", "cust.detection"},
    {"cust.unpair", "cust.unpair"},
    {"cust.voice", "cust.voice"},
};

/* 语音服务里「有没有扬声器」的声明：缺省有；stdin 命令「speaker off」改成没有（
 * 联调用：真实摄像头就没有扬声器，控制中枢要把「我在」和回复放在控制中枢上播出）。
 * 控制中枢读到一次就记住，所以改过之后要重新打开控制中枢应用才生效。stdin 线程改、SDK 的回调线程读，
 * 所以用原子变量。 */
static atomic_int g_hasSpeaker = 1;

#define SET_OH_SDK_OPTION(ret, option, ...)                            \
    do {                                                               \
        (ret) = IotcOhSetOption((option), __VA_ARGS__);                \
        if ((ret) != 0) {                                              \
            VC_LOG("set option %d error %d", (option), (ret));         \
            return (ret);                                             \
        }                                                              \
    } while (0)

static int32_t SwitchPutCharState(const IotcServiceInfo *svc, const char *data, uint32_t len)
{
    (void)svc;
    if (data == NULL || len == 0) {
        VC_LOG("param invalid");
        return -1;
    }
    cJSON *json = cJSON_Parse(data);
    if (json == NULL) {
        VC_LOG("parse error");
        return -1;
    }
    cJSON *item = cJSON_GetObjectItem(json, "on");
    if (item == NULL || !cJSON_IsNumber(item)) {
        cJSON_Delete(json);
        VC_LOG("get on error");
        return -1;
    }
    int32_t on = (int32_t)cJSON_GetNumberValue(item);
    VC_LOG("switch on put %d=>%d", (int)g_switchState, on);
    if (on == 0) {
        g_switchState = false;
    } else if (on == 1) {
        g_switchState = true;
    }
    cJSON_Delete(json);
    return 0;
}

static int32_t SwitchGetCharState(const IotcServiceInfo *svc, char **data, uint32_t *len)
{
    (void)svc;
    if (data == NULL || *data != NULL || len == NULL) {
        VC_LOG("param invalid");
        return -1;
    }
    cJSON *json = cJSON_CreateObject();
    if (json == NULL) {
        VC_LOG("create obj error");
        return -1;
    }
    if (cJSON_AddNumberToObject(json, "on", g_switchState) == NULL) {
        cJSON_Delete(json);
        VC_LOG("add num error");
        return -1;
    }
    *data = cJSON_PrintUnformatted(json);
    cJSON_Delete(json);
    if (*data == NULL) {
        VC_LOG("json print error");
        return -1;
    }
    VC_LOG("switch get %d", (int)g_switchState);
    *len = (uint32_t)strlen(*data);
    return 0;
}

/*
 * 「解除配对」的恢复执行线程：延迟一拍（让 errcode 应答与回读上报先发
 * 出去——put 回调同步恢复的话，恢复会在应答发出前杀掉进程，控制端只见
 * 超时），然后调官方公开 API IotcOhRestore 清配对数据（补丁 0120 保证
 * Wi-Fi 单模也清 auth info），最后 exit(0) 以进程退出模拟设备重启（e2e
 * 夹具以同数据目录再起实例模拟重启回来）。
 * 与 reboot 钩子的关系（有意偏离接缝笔记的原计划「给 NoticeReboot 补真
 * 行为」）：上游在恢复中途调 NoticeReboot，真机直接在钩子里重启即可；
 * VC 的钩子维持只打日志——让 IotcOhRestore 完整返回后再退出，形状与
 * 契约文档 §3 的示例（恢复完成后重启）一致，且保留了返回值
 * 「unpair restore ret N」的可观察性（e2e 钉死 N=0）。
 */
static void *UnpairRestoreThread(void *arg)
{
    (void)arg;
    sleep(1);
    int32_t ret = IotcOhRestore();
    VC_LOG("unpair restore ret %d", ret);
    VC_LOG("simulate device reboot, exiting");
    exit(0);
    return NULL;
}

/* 解除配对命令的 put 处理（契约见 docs/contracts/unpair-command.md）：
 * 特征值 unpair==1 才执行；其余值拒绝（应答 errcode 非零、无回读、无恢复）。
 * 受理即返回成功并调度恢复线程——恢复的实际成败经退出行为可见（模拟重启）。 */
static int32_t UnpairPutCharState(const char *data, uint32_t len)
{
    if (data == NULL || len == 0) {
        VC_LOG("param invalid");
        return -1;
    }
    cJSON *json = cJSON_Parse(data);
    if (json == NULL) {
        VC_LOG("parse error");
        return -1;
    }
    cJSON *item = cJSON_GetObjectItem(json, "unpair");
    if (item == NULL || !cJSON_IsNumber(item)) {
        cJSON_Delete(json);
        VC_LOG("get unpair error");
        return -1;
    }
    const int32_t unpair = (int32_t)cJSON_GetNumberValue(item);
    cJSON_Delete(json);
    if (unpair != 1) {
        VC_LOG("unpair put rejected %d", (int)unpair);
        return -1;
    }
    pthread_t tid;
    if (pthread_create(&tid, NULL, UnpairRestoreThread, NULL) != 0) {
        VC_LOG("create restore thread error");
        return -1;
    }
    (void)pthread_detach(tid);
    /* 调度成功才宣告「已调度」（放 pthread_create 之前的话，失败路径会
     * 留下不实日志）。 */
    VC_LOG("unpair put accepted, restore scheduled");
    return 0;
}

static int32_t PutCharState(const IotcCharState state[], uint32_t num)
{
    if (state == NULL || num == 0) {
        VC_LOG("param invalid");
        return -1;
    }
    for (uint32_t i = 0; i < num; ++i) {
        if (strcmp(state[i].svcId, "switch") == 0) {
            return SwitchPutCharState(NULL, state[i].data, state[i].len);
        }
        if (strcmp(state[i].svcId, "cust.unpair") == 0) {
            return UnpairPutCharState(state[i].data, state[i].len);
        }
    }
    return 0;
}

static int32_t GetCharState(const IotcCharState state[], char *out[], uint32_t len[], uint32_t num)
{
    if (state == NULL || out == NULL || len == NULL || num == 0) {
        VC_LOG("param invalid");
        return -1;
    }
    int32_t ret = 0;
    for (uint32_t i = 0; i < num; ++i) {
        if (strcmp(state[i].svcId, "switch") == 0) {
            int32_t curRet = SwitchGetCharState(NULL, &out[i], &len[i]);
            if (curRet != 0) {
                ret = curRet;
            }
            continue;
        }
        /* PUT 的回读会覆盖 put 数组里的全部服务（UpdateCharStateByGetChar
         * 对 NULL 数据零容错），cust.unpair 必须应答，否则整条 PUT 链报错。
         * 命令为边沿触发、无状态语义，回读恒为未挂起态（契约文档 §2）；
         * 产物走 malloc（SDK 用 onProfFree 释放，见 FreeReportData）。 */
        if (strcmp(state[i].svcId, "cust.unpair") == 0) {
            char *text = strdup("{\"unpair\":0}");
            if (text == NULL) {
                ret = -1;
                continue;
            }
            out[i] = text;
            len[i] = (uint32_t)strlen(text);
        }
        /* 「语音」服务的两个只读特征（契约 docs/contracts/wake-event.md §1）：虚拟摄像头
         * 有麦克风也有扬声器（它按契约应答音频上行的请求）。 */
        if (strcmp(state[i].svcId, "cust.voice") == 0) {
            const char *hasSpeaker = atomic_load(&g_hasSpeaker) != 0 ? "true" : "false";
            char voice[48] = {0};
            (void)snprintf(voice, sizeof(voice), "{\"mic\":true,\"speaker\":%s}", hasSpeaker);
            char *text = strdup(voice);
            if (text == NULL) {
                ret = -1;
                continue;
            }
            out[i] = text;
            len[i] = (uint32_t)strlen(text);
        }
    }
    return ret;
}

static int32_t ReportAll(void)
{
    IotcCharState reportInfo[1] = {{0}};
    reportInfo[0].svcId = "switch";
    int32_t ret = SwitchGetCharState(NULL, (char **)&reportInfo[0].data, &reportInfo[0].len);
    if (ret != 0) {
        return ret;
    }
    ret = IotcOhDevReportCharState(reportInfo, 1);
    free((void *)reportInfo[0].data);
    return ret;
}

/* 真随机数：事件实例标识（eventId）的来源；也上交给 SDK 的 TRNG 回调。 */
static int32_t GetTrng(uint8_t *buf, uint32_t len)
{
    if (buf == NULL || len == 0) {
        return -1;
    }
    FILE *fp = fopen("/dev/urandom", "rb");
    if (fp == NULL) {
        VC_LOG("open urandom error");
        return -1;
    }
    size_t readLen = fread(buf, 1, len, fp);
    (void)fclose(fp);
    return (readLen == len) ? 0 : -1;
}

/*
 * 「有人经过」事件上报（docs/contracts/person-passed-event.md §3 的参考实现）：
 * eventType 固定 cust.personPassed；eventId 为 24 字符 hex 的唯一实例标识
 * （12 随机字节）；timestamp 为 epoch 毫秒。IotcOhDevReportCharState 内部
 * 会等异步执行器完成，栈上的 data 缓冲在返回后不再被引用。
 */
static int32_t ReportPersonPassed(void)
{
    uint8_t rnd[12] = {0};
    if (GetTrng(rnd, sizeof(rnd)) != 0) {
        return -1;
    }
    char eventId[25] = {0};
    for (int i = 0; i < (int)sizeof(rnd); ++i) {
        (void)sprintf(&eventId[i * 2], "%02x", rnd[i]);
    }
    long long timestampMs = 0;
    struct timespec now = {0};
    if (clock_gettime(CLOCK_REALTIME, &now) == 0) {
        timestampMs = (long long)now.tv_sec * 1000 + now.tv_nsec / 1000000;
    }
    char data[160] = {0};
    const int len = snprintf(data, sizeof(data),
        "{\"eventType\":\"cust.personPassed\",\"eventId\":\"%s\",\"timestamp\":%lld}",
        eventId, timestampMs);
    if (len <= 0 || (size_t)len >= sizeof(data)) {
        return -1;
    }
    IotcCharState reportInfo[1] = {{0}};
    reportInfo[0].svcId = "cust.detection";
    reportInfo[0].data = data;
    reportInfo[0].len = (uint32_t)len;
    return IotcOhDevReportCharState(reportInfo, 1);
}

/*
 * 唤醒上报（docs/contracts/wake-event.md §3 的参考实现）：eventType 固定 cust.wake；
 * wakeId 为 24 字符 hex 的唯一实例标识（12 随机字节），同一次唤醒的重发不变；带唤醒
 * 分数与音量；timestamp 为 epoch 毫秒。IotcOhDevReportCharState 内部会等异步执行器
 * 完成，栈上的 data 缓冲在返回后不再被引用。
 */
static int32_t ReportWake(double score, double loudness)
{
    uint8_t rnd[12] = {0};
    if (GetTrng(rnd, sizeof(rnd)) != 0) {
        return -1;
    }
    char wakeId[25] = {0};
    for (int i = 0; i < (int)sizeof(rnd); ++i) {
        (void)sprintf(&wakeId[i * 2], "%02x", rnd[i]);
    }
    long long timestampMs = 0;
    struct timespec now = {0};
    if (clock_gettime(CLOCK_REALTIME, &now) == 0) {
        timestampMs = (long long)now.tv_sec * 1000 + now.tv_nsec / 1000000;
    }
    char data[160] = {0};
    const int len = snprintf(data, sizeof(data),
        "{\"eventType\":\"cust.wake\",\"wakeId\":\"%s\",\"score\":%g,\"loudness\":%g,\"timestamp\":%lld}",
        wakeId, score, loudness, timestampMs);
    if (len <= 0 || (size_t)len >= sizeof(data)) {
        return -1;
    }
    IotcCharState reportInfo[1] = {{0}};
    reportInfo[0].svcId = "cust.voice";
    reportInfo[0].data = data;
    reportInfo[0].len = (uint32_t)len;
    return IotcOhDevReportCharState(reportInfo, 1);
}

/*
 * stdin 行协议（测试注入与手动联调的触发通道，主信号线程之外的独立线程）：
 *   person       单发一次「有人经过」
 *   burst <N>    连发 N 次（密集上报测试）
 *   wake [分数 [音量]]   上报一次唤醒；分数、音量缺省 80、30
 *   speaker on|off       声明有没有扬声器（缺省 on）；控制中枢收到设备的回读后按它决定声音在哪里播出
 * 未配对时调用无副作用（SDK 只向会话活跃的控制端发送）。
 */
static void *StdinTriggerLoop(void *arg)
{
    (void)arg;
    char line[128];
    while (fgets(line, sizeof(line), stdin) != NULL) {
        size_t len = strlen(line);
        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) {
            line[--len] = '\0';
        }
        if (strcmp(line, "person") == 0) {
            int32_t ret = ReportPersonPassed();
            VC_LOG("person report ret %d", ret);
        } else if (strncmp(line, "burst ", 6) == 0) {
            const int count = atoi(&line[6]);
            if (count > 0 && count <= 1000) {
                for (int i = 0; i < count; ++i) {
                    int32_t ret = ReportPersonPassed();
                    if (ret != 0) {
                        VC_LOG("burst report %d error %d", i, ret);
                        break;
                    }
                }
                VC_LOG("burst of %d sent", count);
            } else {
                VC_LOG("invalid burst count: %s", &line[6]);
            }
        } else if (strcmp(line, "wake") == 0 || strncmp(line, "wake ", 5) == 0) {
            /* 参数没给全时保持缺省（sscanf 匹配失败不改写目标） */
            double score = 80;
            double loudness = 30;
            (void)sscanf(&line[4], " %lf %lf", &score, &loudness);
            int32_t ret = ReportWake(score, loudness);
            VC_LOG("wake report (score %g, loudness %g) ret %d", score, loudness, ret);
        } else if (strcmp(line, "speaker on") == 0 || strcmp(line, "speaker off") == 0) {
            atomic_store(&g_hasSpeaker, strcmp(line, "speaker on") == 0 ? 1 : 0);
            VC_LOG("voice features now: mic true, speaker %s",
                atomic_load(&g_hasSpeaker) != 0 ? "true" : "false");
        } else if (len > 0) {
            VC_LOG("unknown command: %s", line);
        }
    }
    return NULL;
}

static int32_t GetPincode(uint8_t *buf, uint32_t bufLen)
{
    /*
     * SPEKE 的 PIN 契约（lan_search_peer_mngr.c）：IOTC_PINCODE_LEN（8）个
     * 原始字节，无结尾符。原实现用 strcpy_s——它要求目标区有容纳 NUL 的余量，
     * 恰好 8 字符的开发 PIN（默认 "01234567"）必然失败，SPEKE 会话建不起来，
     * 控制端只见协商超时。按字节拷贝修正；短于 8 字符的 PIN 低位补零
     * （会话缓冲区先被清零），开发 PIN 约定 8 字符。
     */
    const size_t pinLen = strlen(g_config.pin);
    if (buf == NULL || pinLen == 0 || pinLen > IOTC_PINCODE_LEN || bufLen < pinLen) {
        VC_LOG("param invalid");
        return -1;
    }
    if (memcpy_s(buf, bufLen, g_config.pin, pinLen) != EOK) {
        return -1;
    }
    return 0;
}

static int32_t GetAcKey(uint8_t *buf, uint32_t bufLen)
{
    if (buf == NULL || bufLen < IOTC_AC_KEY_LEN) {
        VC_LOG("param invalid");
        return -1;
    }
    if (memcpy_s(buf, bufLen, VC_DEFAULT_AC_KEY, sizeof(VC_DEFAULT_AC_KEY)) != EOK) {
        return -1;
    }
    return 0;
}

static int32_t GetRootCa(const char **ca[], uint32_t *num)
{
    /* 本项目第一版不部署云平台，无根证书可上交；与官方样例一致返回空列表 */
    static const char *caCert[] = {NULL};
    if (ca == NULL || num == NULL) {
        return -1;
    }
    *ca = caCert;
    *num = sizeof(caCert) / sizeof(caCert[0]);
    return 0;
}

static int32_t NoticeReboot(int32_t res)
{
    VC_LOG("notice reboot res %d", res);
    return 0;
}

static void FreeReportData(void *ptr)
{
    free(ptr);
}

static int32_t EnsureDataDir(const char *path)
{
    /* SDK 的 KV 实现只 mkdir 一层（adapter/kv/posix/iotc_kv.c），这里逐级建好 */
    char buf[VC_DATA_DIR_MAX_LEN];
    size_t len = strlen(path);
    if (len == 0 || len >= sizeof(buf)) {
        return -1;
    }
    if (strcpy_s(buf, sizeof(buf), path) != EOK) {
        return -1;
    }
    if (buf[len - 1] != '/') {
        buf[len] = '/';
        buf[len + 1] = '\0';
    }
    for (char *p = buf + 1; *p != '\0'; ++p) {
        if (*p != '/') {
            continue;
        }
        *p = '\0';
        if (mkdir(buf, 0700) != 0 && errno != EEXIST) {
            VC_LOG("mkdir %s error", buf);
            return -1;
        }
        *p = '/';
    }
    return 0;
}

static void PrintUsage(const char *prog)
{
    printf("用法：%s [选项]\n"
           "以 Wi-Fi 单模瘦设备的方式启动 OneConnect 设备侧组件（虚拟摄像头）。\n"
           "身份与运行参数既可用命令行选项，也可用环境变量（命令行优先）：\n"
           "  --sn <序列号>        环境变量 VC_SN，默认 " VC_DEFAULT_SN "\n"
           "  --prod-id <产品标识>  环境变量 VC_PROD_ID，默认 " VC_DEFAULT_PROD_ID
           "（SDK 要求恰好 5 个字符）\n"
           "  --name <设备名称>     环境变量 VC_NAME，默认 " VC_DEFAULT_NAME "\n"
           "  --dev-type-id <类型>  环境变量 VC_DEV_TYPE_ID，默认 " VC_DEFAULT_DEV_TYPE_ID
           "（SDK 要求恰好 4 个字符）\n"
           "  --pin <配网PIN>      环境变量 VC_PIN，默认官方样例值 " VC_DEFAULT_PIN "\n"
           "  --data-dir <目录>    环境变量 VC_DATA_DIR，默认 " VC_DEFAULT_DATA_DIR
           "（SDK 持久化数据目录；并排运行的实例必须各用一个目录）\n"
           "  --log-level <0-6>    环境变量 VC_LOG_LEVEL，默认 5（INFO）\n"
           "  --snapshot-bind <地址>\n"
           "                       环境变量 VC_SNAPSHOT_BIND，取图接口监听的 IPv4 地址，默认 "
           VC_DEFAULT_SNAPSHOT_BIND "\n"
           "  -h, --help           显示本帮助\n"
           "启动后从 stdin 逐行读触发命令（联调与测试的注入通道）：\n"
           "  person       上报一次「有人经过」事件（契约见 docs/contracts/person-passed-event.md）\n"
           "  burst <N>    连发 N 次该事件（密集上报）\n"
           "  wake [分数 [音量]]\n"
           "               上报一次唤醒（契约见 docs/contracts/wake-event.md），分数、音量缺省 80、30\n"
           "收到 SIGINT/SIGTERM 后优雅退出。\n",
           prog);
}

static bool CopyConfigStr(char *dst, size_t dstSize, const char *src, const char *envName,
                          const char *fallback)
{
    const char *value = src;
    if (value == NULL) {
        value = getenv(envName);
    }
    if (value == NULL) {
        value = fallback;
    }
    if (strlen(value) >= dstSize) {
        VC_LOG("配置值过长（%s）", value);
        return false;
    }
    if (strcpy_s(dst, dstSize, value) != EOK) {
        return false;
    }
    return true;
}

static bool LoadConfig(int argc, char *argv[])
{
    static const struct option longOptions[] = {
        {"sn", required_argument, NULL, 's'},
        {"prod-id", required_argument, NULL, 'p'},
        {"name", required_argument, NULL, 'n'},
        {"dev-type-id", required_argument, NULL, 't'},
        {"pin", required_argument, NULL, 'P'},
        {"data-dir", required_argument, NULL, 'd'},
        {"log-level", required_argument, NULL, 'l'},
        {"snapshot-bind", required_argument, NULL, 'b'},
        {"help", no_argument, NULL, 'h'},
        {NULL, 0, NULL, 0},
    };
    const char *sn = NULL;
    const char *prodId = NULL;
    const char *name = NULL;
    const char *devTypeId = NULL;
    const char *pin = NULL;
    const char *dataDir = NULL;
    const char *logLevel = NULL;
    const char *snapshotBind = NULL;
    int32_t opt;
    while ((opt = getopt_long(argc, argv, "h", longOptions, NULL)) != -1) {
        switch (opt) {
            case 's':
                sn = optarg;
                break;
            case 'p':
                prodId = optarg;
                break;
            case 'n':
                name = optarg;
                break;
            case 't':
                devTypeId = optarg;
                break;
            case 'P':
                pin = optarg;
                break;
            case 'd':
                dataDir = optarg;
                break;
            case 'l':
                logLevel = optarg;
                break;
            case 'b':
                snapshotBind = optarg;
                break;
            case 'h':
                PrintUsage(argv[0]);
                exit(0);
            default:
                PrintUsage(argv[0]);
                return false;
        }
    }
    if (!CopyConfigStr(g_config.sn, sizeof(g_config.sn), sn, "VC_SN", VC_DEFAULT_SN) ||
        !CopyConfigStr(g_config.prodId, sizeof(g_config.prodId), prodId, "VC_PROD_ID",
            VC_DEFAULT_PROD_ID) ||
        !CopyConfigStr(g_config.name, sizeof(g_config.name), name, "VC_NAME", VC_DEFAULT_NAME) ||
        !CopyConfigStr(g_config.devTypeId, sizeof(g_config.devTypeId), devTypeId, "VC_DEV_TYPE_ID",
            VC_DEFAULT_DEV_TYPE_ID) ||
        !CopyConfigStr(g_config.pin, sizeof(g_config.pin), pin, "VC_PIN", VC_DEFAULT_PIN) ||
        !CopyConfigStr(g_config.dataDir, sizeof(g_config.dataDir), dataDir, "VC_DATA_DIR",
            VC_DEFAULT_DATA_DIR) ||
        !CopyConfigStr(g_config.snapshotBind, sizeof(g_config.snapshotBind), snapshotBind,
            "VC_SNAPSHOT_BIND", VC_DEFAULT_SNAPSHOT_BIND)) {
        return false;
    }
    g_config.logLevel = IOTC_LOG_LEVEL_INFO;
    const char *levelStr = (logLevel != NULL) ? logLevel : getenv("VC_LOG_LEVEL");
    if (levelStr != NULL) {
        char *end = NULL;
        long level = strtol(levelStr, &end, 10);
        if (end == levelStr || *end != '\0' || level < 0 || level > 6) {
            VC_LOG("非法日志等级 %s（0-6）", levelStr);
            return false;
        }
        g_config.logLevel = (uint32_t)level;
    }
    return true;
}

static int32_t StartDevice(void)
{
    int32_t ret = IotcOhDevInit();
    if (ret != 0) {
        VC_LOG("init device error %d", ret);
        return ret;
    }

    ret = IotcOhWifiEnable();
    if (ret != 0) {
        VC_LOG("enable wifi connect error %d", ret);
        return ret;
    }

    SET_OH_SDK_OPTION(ret, IOTC_OH_OPTION_DEVICE_PUT_CHAR_STATE_CALLBACK, PutCharState);
    SET_OH_SDK_OPTION(ret, IOTC_OH_OPTION_DEVICE_GET_CHAR_STATE_CALLBACK, GetCharState);
    SET_OH_SDK_OPTION(ret, IOTC_OH_OPTION_DEVICE_REPORT_ALL_CALLBACK, ReportAll);
    SET_OH_SDK_OPTION(ret, IOTC_OH_OPTION_DEVICE_GET_PINCODE_CALLBACK, GetPincode);
    SET_OH_SDK_OPTION(ret, IOTC_OH_OPTION_DEVICE_GET_AC_KEY_CALLBACK, GetAcKey);
    SET_OH_SDK_OPTION(ret, IOTC_OH_OPTION_DEVICE_DATA_FREE_CALLBACK, FreeReportData);
    SET_OH_SDK_OPTION(ret, IOTC_OH_OPTION_DEVICE_REBOOT_CALLBACK, NoticeReboot);
    SET_OH_SDK_OPTION(ret, IOTC_OH_OPTION_DEVICE_TRNG_CALLBACK, GetTrng);
    SET_OH_SDK_OPTION(ret, IOTC_OH_OPTION_DEVICE_DEV_INFO, &g_devInfo);
    SET_OH_SDK_OPTION(ret, IOTC_OH_OPTION_DEVICE_SVC_INFO, g_svcInfo,
        sizeof(g_svcInfo) / sizeof(g_svcInfo[0]));
    SET_OH_SDK_OPTION(ret, IOTC_OH_OPTION_WIFI_GET_CERT_CALLBACK, GetRootCa);
    SET_OH_SDK_OPTION(ret, IOTC_OH_OPTION_SDK_CONFIG_PATH, g_config.dataDir);
    SET_OH_SDK_OPTION(ret, IOTC_OH_OPTION_SDK_LOG_LEVEL, g_config.logLevel);

    ret = IotcOhMain();
    if (ret != 0) {
        VC_LOG("iotc oh main error %d", ret);
        return ret;
    }
    VC_LOG("iotc oh main started");
    return 0;
}

static void StopDevice(void)
{
    int32_t ret = IotcOhStop();
    if (ret != 0) {
        VC_LOG("iotc stop error %d", ret);
    }
    ret = IotcOhWifiDisable();
    if (ret != 0) {
        VC_LOG("iotc wifi disable error %d", ret);
    }
    ret = IotcOhDevDeinit();
    if (ret != 0) {
        VC_LOG("iotc dev info deinit error %d", ret);
    }
}

int main(int argc, char *argv[])
{
    /* stdout 重定向到文件时是全缓冲，设备侧服务的就绪/运行日志会整段滞留在
     * 进程缓冲区里（实测卡在 4096 字节边界），联调看日志和 e2e 的就绪检测
     * 都依赖这些行实时落盘，改成行缓冲 */
    (void)setvbuf(stdout, NULL, _IOLBF, 0);
    if (!LoadConfig(argc, argv)) {
        return 2;
    }
    if (EnsureDataDir(g_config.dataDir) != 0) {
        VC_LOG("建数据目录失败 %s", g_config.dataDir);
        return 2;
    }
    printf("virtual_camera identity: sn=%s prodId=%s devTypeId=%s name=%s dataDir=%s logLevel=%u\n",
           g_config.sn, g_config.prodId, g_config.devTypeId, g_config.name, g_config.dataDir,
           g_config.logLevel);

    /* 拦截退出信号再启动框架，保证框架线程不会因默认处置直接终结 */
    sigset_t waitSet;
    sigemptyset(&waitSet);
    sigaddset(&waitSet, SIGINT);
    sigaddset(&waitSet, SIGTERM);
    if (sigprocmask(SIG_BLOCK, &waitSet, NULL) != 0) {
        VC_LOG("block signals error");
        return 2;
    }

    int32_t ret = StartDevice();
    if (ret != 0) {
        return ret;
    }

    /* stdin 触发线程：与主线程的信号等待并行，进程退出随主线程结束。 */
    pthread_t triggerThread;
    if (pthread_create(&triggerThread, NULL, StdinTriggerLoop, NULL) != 0) {
        VC_LOG("create stdin trigger thread error");
        StopDevice();
        return 2;
    }
    (void)pthread_detach(triggerThread);

    /* 取图接口线程：监听失败时它自己在日志里说明，协议功能照常运行。 */
    (void)StartSnapshotServer(g_config.snapshotBind);

    int sig = 0;
    while (sigwait(&waitSet, &sig) != 0) {
        /* 无信号时不出循环 */
    }
    printf("virtual_camera received signal %d, stopping\n", sig);

    StopDevice();
    printf("virtual_camera stopped\n");
    return 0;
}
