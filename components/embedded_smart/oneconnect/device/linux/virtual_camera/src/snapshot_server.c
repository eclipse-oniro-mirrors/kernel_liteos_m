/*
 * 媒体接口：取图与语音，控制中枢经局域网访问设备时的 HTTP 端点，是取图通道约定
 * （docs/contracts/snapshot-image.md）和语音通道约定（docs/contracts/voice-channel.md）
 * 在设备侧的参考实现。
 *
 * 它独立于 OneConnect 的控制通道：不经 CoAP，也不加密。但它和实时画面一样
 * 属于媒体通道，要校验请求方：请求头里带着令牌，设备用自己
 * 保存的配对凭据算出令牌，两者一致才放行。所以它默认只监听本机回环地址，需要被
 * 局域网里的控制中枢访问时，由启动参数指定网卡地址。
 *
 * 令牌每次请求时现算：配对凭据是设备侧组件保存的，解除配对或者重新配对之后，
 * 令牌随之改变，这里不需要另外处理。
 *
 * 虚拟摄像头没有图像和麦克风来源：取图返回一幅固定的图片（src/snapshot.jpg），
 * 音频上行送出一段固定的录音（src/uplink.pcm），都在构建时由 CMake 转成 C 数组。
 * 这里要提供的是接口的形状：请求头、端口、路径、应答头和正文。
 */
#include "snapshot_server.h"

/* memmem 是 GNU 扩展：先定义 _GNU_SOURCE 再包含系统头（string.h） */
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <ctype.h>
#include <errno.h>
#include <mbedtls/md.h>
#include <netinet/in.h>
#include <pthread.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#include "iotc_errcode.h"
#include "iotc_svc_dev.h"

#define SNAPSHOT_PATH "/snapshot.jpg"
#define AUDIO_PATH "/audio"
#define SPEECH_PATH "/speech"
#define REQUEST_HEAD_MAX 8192 /* 请求头最多读这么多字节；下行的头加正文一起读 */
#define IO_TIMEOUT_SEC 5      /* 等对端把请求发完、或把应答收走的时限 */
#define AUDIO_STREAM_TIMEOUT_SEC 31 /* 音频上行：正文流式送完为止（契约最长 30 秒，留余量） */

/* 令牌的约定（docs/contracts/snapshot-image.md 第 4 节）：以 authCode 字符串的字节为密钥，
 * 对固定文字计算 HMAC-SHA256，结果写成小写的十六进制。 */
#define MEDIA_TOKEN_LABEL "oneconnect-media-token-v1"
#define MEDIA_TOKEN_LEN 64
/* 请求头的字段名不分大小写，比较前把这一行转成小写。 */
#define AUTHORIZATION_FIELD "authorization:"
#define BEARER_SCHEME "bearer"
/* 冒号后、认证方式后的空白可以有也可以没有（HTTP 的规定），控制中枢的系统 HTTP 库发出来的是
 * 「authorization:Bearer …」：字段名是小写，冒号后没有空格（2026-12-21 上板时抓到）。
 * 最多容许这么多字节的空白，再多就当作不是这个字段。 */
#define HEADER_WHITESPACE_MAX 8
#define HEADER_PREFIX_MAX \
    (sizeof(AUTHORIZATION_FIELD) - 1 + HEADER_WHITESPACE_MAX + sizeof(BEARER_SCHEME) - 1 + \
        HEADER_WHITESPACE_MAX + MEDIA_TOKEN_LEN + 2)

extern const unsigned char kSnapshotJpeg[];
extern const size_t kSnapshotJpegSize;
extern const unsigned char kUplinkPcm[];
extern const size_t kUplinkPcmSize;

#define VC_SNAPSHOT_LOG(...)                              \
    do {                                                  \
        printf("virtual_camera[SnapshotServer] ");        \
        printf(__VA_ARGS__);                              \
        printf("\n");                                     \
    } while (0)

static pthread_mutex_t g_tokenMutex = PTHREAD_MUTEX_INITIALIZER;
static char g_loggedToken[MEDIA_TOKEN_LEN + 1]; /* 最近一次写进日志的令牌，用来发现令牌变了 */

static bool SendAll(int fd, const void *buf, size_t len)
{
    const unsigned char *p = buf;
    while (len > 0) {
        ssize_t n = send(fd, p, len, 0);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            return false;
        }
        p += n;
        len -= (size_t)n;
    }
    return true;
}

static void SendResponse(int fd, const char *status, const char *contentType, const void *body,
    size_t bodyLen)
{
    /* 应答后即关闭连接：HTTP/1.0 与 1.1 的客户端都按此处理，不必解析请求里的连接选项 */
    char head[256];
    int n = snprintf(head, sizeof(head),
        "HTTP/1.1 %s\r\n"
        "Content-Type: %s\r\n"
        "Content-Length: %zu\r\n"
        "Connection: close\r\n"
        "\r\n",
        status, contentType, bodyLen);
    if (n <= 0 || (size_t)n >= sizeof(head)) {
        return;
    }
    (void)SendAll(fd, head, (size_t)n);
    (void)SendAll(fd, body, bodyLen);
}

static void SendUnauthorized(int fd, const char *why)
{
    char body[160];
    int n = snprintf(body, sizeof(body), "%s\n", why);
    /* 说明文字过长时 snprintf 返回的是它本来想写的长度，按实际写进缓冲区的长度发送 */
    if (n < 0) {
        n = 0;
    } else if ((size_t)n >= sizeof(body)) {
        n = (int)sizeof(body) - 1;
    }
    SendResponse(fd, "401 Unauthorized", "text/plain", body, (size_t)n);
}

/* 读请求头直到空行；对端先关闭或超过上限时，读到多少算多少。返回读到的字节数。 */
static size_t ReadRequestHead(int fd, char *buf, size_t size)
{
    static const char endOfHead[] = "\r\n\r\n";
    size_t used = 0;
    while (used < size) {
        /* 从上一次读入的数据末尾往前 3 个字节开始找：终止符可能跨在两次读入之间 */
        size_t from = (used > sizeof(endOfHead) - 2) ? used - (sizeof(endOfHead) - 2) : 0;
        ssize_t n = recv(fd, buf + used, size - used, 0);
        if (n <= 0) {
            break;
        }
        used += (size_t)n;
        /* 请求头之后如果还跟着数据，终止符就不在缓冲区的末尾，所以要在本次读入的范围里找 */
        for (size_t i = from; i + sizeof(endOfHead) - 1 <= used; i++) {
            if (memcmp(buf + i, endOfHead, sizeof(endOfHead) - 1) == 0) {
                return used;
            }
        }
    }
    return used;
}

/* 请求行是否是「POST <path> HTTP/1.x」。路径区分大小写、须完整匹配。 */
static bool IsPostFor(const char *head, size_t headLen, const char *path)
{
    static const char method[] = "POST ";
    static const char version[] = " HTTP/1.";
    size_t pathLen = strlen(path);
    size_t lineLen = 0;
    while (lineLen < headLen && head[lineLen] != '\r' && head[lineLen] != '\n') {
        lineLen++;
    }
    /* 「POST 」+ 路径 +「 HTTP/1.」+ 一个版本数字，恰好这么长 */
    if (lineLen != sizeof(method) - 1 + pathLen + sizeof(version) - 1 + 1) {
        return false;
    }
    if (memcmp(head, method, sizeof(method) - 1) != 0 ||
        memcmp(head + lineLen - 9, version, sizeof(version) - 1) != 0) {
        return false;
    }
    return memcmp(head + sizeof(method) - 1, path, pathLen) == 0;
}

/* 从请求头文本里取 Content-Length 的值；没有或解析不了返回 0。头后面可能已经带着
 * 正文的开头（ReadRequestHead 一次 recv 会读过头），头文本按空行截断后再找。 */
static size_t RequestContentLength(const char *head, size_t headLen)
{
    static const char marker[] = "content-length:";
    /* 只看空行之前的部分 */
    const char *end = memmem(head, headLen, "\r\n\r\n", 4);
    const size_t textLen = (end != NULL) ? (size_t)(end - head) + 4 : headLen;
    for (size_t i = 0; i + sizeof(marker) - 1 <= textLen; i++) {
        if (strncasecmp(head + i, marker, sizeof(marker) - 1) != 0) {
            continue;
        }
        size_t at = i + sizeof(marker) - 1;
        while (at < textLen && (head[at] == ' ' || head[at] == '\t')) {
            at++;
        }
        /* 值的字段以 CR 结尾（读到的头文本在空行处截断）；拷出来加结尾符再解析，
         * 不依赖缓冲区之外的内容 */
        char value[32];
        size_t valueLen = 0;
        while (at < textLen && head[at] != '\r' && valueLen + 1 < sizeof(value)) {
            value[valueLen++] = head[at++];
        }
        value[valueLen] = '\0';
        return (size_t)strtoull(value, NULL, 10);
    }
    return 0;
}

/* 请求行是否是「GET <path> HTTP/1.x」。路径区分大小写。 */
static bool IsGetFor(const char *head, size_t headLen, const char *path)
{
    static const char method[] = "GET ";
    static const char version[] = " HTTP/1.";
    size_t pathLen = strlen(path);
    size_t lineLen = 0;
    while (lineLen < headLen && head[lineLen] != '\r' && head[lineLen] != '\n') {
        lineLen++;
    }
    /* 「GET 」+ 路径 +「 HTTP/1.」+ 一个版本数字 */
    if (lineLen != sizeof(method) - 1 + pathLen + sizeof(version) - 1 + 1) {
        return false;
    }
    return memcmp(head, method, sizeof(method) - 1) == 0 &&
        memcmp(head + sizeof(method) - 1, path, pathLen) == 0 &&
        memcmp(head + sizeof(method) - 1 + pathLen, version, sizeof(version) - 1) == 0;
}

static void WriteLowerHex(const unsigned char *bytes, size_t count, char *out)
{
    static const char digits[] = "0123456789abcdef";
    for (size_t i = 0; i < count; i++) {
        out[2 * i] = digits[bytes[i] >> 4];
        out[2 * i + 1] = digits[bytes[i] & 0x0F];
    }
    out[2 * count] = '\0';
}

/*
 * 用设备当前保存的配对凭据算出令牌，写进 token（MEDIA_TOKEN_LEN + 1 个字符的位置）。
 * 设备还没有配对凭据，或者计算失败时返回 false，此时任何请求都不放行。
 */
static bool CurrentMediaToken(char *token)
{
    bool isExist = false;
    DevAuthInfo info;
    (void)memset(&info, 0, sizeof(info));
    if (DevSvcProxyGetAuthInfo(&isExist, &info) != IOTC_OK || !isExist) {
        return false;
    }

    /* 设备侧组件把控制中枢发来的 authCode 还原成 16 个字节保存。控制中枢发来的是这 16 个字节的
     * 小写十六进制（32 个字符），令牌以这个字符串为密钥，所以这里先把它还原成同样的字符串。 */
    char authCode[BLE_AUTHCODE_LEN * 2 + 1];
    WriteLowerHex(info.authCode, BLE_AUTHCODE_LEN, authCode);

    unsigned char mac[32];
    const mbedtls_md_info_t *md = mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
    if (md == NULL ||
        mbedtls_md_hmac(md, (const unsigned char *)authCode, strlen(authCode),
            (const unsigned char *)MEDIA_TOKEN_LABEL, sizeof(MEDIA_TOKEN_LABEL) - 1, mac) != 0) {
        return false;
    }
    WriteLowerHex(mac, sizeof(mac), token);
    return true;
}

/* 耗时不随比较的内容变化。两边长度不同时直接判为不同。 */
static bool SameSecret(const char *a, const char *b, size_t len)
{
    unsigned char diff = 0;
    for (size_t i = 0; i < len; i++) {
        diff |= (unsigned char)(a[i] ^ b[i]);
    }
    return diff == 0;
}

/* 跳过开头的空格或制表符（最多 HEADER_WHITESPACE_MAX 个）。返回剩下的字符数。 */
static size_t SkipWhitespace(const char **text, size_t len)
{
    size_t skipped = 0;
    while (skipped < len && skipped < HEADER_WHITESPACE_MAX &&
           ((*text)[skipped] == ' ' || (*text)[skipped] == '\t')) {
        skipped++;
    }
    *text += skipped;
    return len - skipped;
}

/*
 * 校验请求里的令牌。通过时返回 true。不通过时已经写出 401 的应答，返回 false。
 * 请求头的字段名不分大小写，冒号后的空白可有可无：下面把每个字段行的开头复制出来、转成
 * 小写后再找 Authorization 字段。令牌本身是十六进制的小写字符串，转成小写不影响比较。
 */
static bool RequestIsAuthorized(int fd, const char *head, size_t headLen)
{
    char expected[MEDIA_TOKEN_LEN + 1];
    if (!CurrentMediaToken(expected)) {
        VC_SNAPSHOT_LOG("refused: this device has no pairing credential yet");
        SendUnauthorized(fd, "no pairing credential on this device");
        return false;
    }

    /* 令牌变了（重新配对或者解除了配对）时写一行日志：开发时要用它核对取图请求 */
    (void)pthread_mutex_lock(&g_tokenMutex);
    if (strncmp(g_loggedToken, expected, sizeof(g_loggedToken)) != 0) {
        (void)memcpy(g_loggedToken, expected, sizeof(g_loggedToken));
        VC_SNAPSHOT_LOG("pairing credential changed; snapshot requests must now carry %s", expected);
    }
    (void)pthread_mutex_unlock(&g_tokenMutex);

    static const size_t fieldLen = sizeof(AUTHORIZATION_FIELD) - 1;
    static const size_t schemeLen = sizeof(BEARER_SCHEME) - 1;
    /* 每个请求头字段只看开头这一段：字段名、空白、认证方式、空白，再加一个令牌。 */
    char lowered[HEADER_PREFIX_MAX];
    const char *line = head;
    const char *end = head + headLen;
    while (line < end) {
        const char *lineEnd = memchr(line, '\n', (size_t)(end - line));
        if (lineEnd == NULL) {
            break;
        }
        size_t lineLen = (size_t)(lineEnd - line);
        size_t kept = lineLen < sizeof(lowered) ? lineLen : sizeof(lowered);
        /* 请求头的字段名不分大小写。把这一行的开头复制出来转成小写再比较，请求本身不改动，
         * 后面判断请求行时还要用它。令牌是十六进制的小写字符串，不受影响。 */
        for (size_t i = 0; i < kept; i++) {
            lowered[i] = (char)tolower((unsigned char)line[i]);
        }
        if (kept > fieldLen && memcmp(lowered, AUTHORIZATION_FIELD, fieldLen) == 0) {
            const char *presented = lowered + fieldLen;
            size_t presentedLen = SkipWhitespace(&presented, kept - fieldLen);
            /* 去掉行尾的回车 */
            if (presentedLen > 0 && presented[presentedLen - 1] == '\r') {
                presentedLen--;
            }
            if (presentedLen > schemeLen && memcmp(presented, BEARER_SCHEME, schemeLen) == 0) {
                presented += schemeLen;
                presentedLen = SkipWhitespace(&presented, presentedLen - schemeLen);
                if (presentedLen == MEDIA_TOKEN_LEN &&
                    SameSecret(presented, expected, MEDIA_TOKEN_LEN)) {
                    return true;
                }
            }
            SendUnauthorized(fd, "unknown or missing token");
            return false;
        }
        line = lineEnd + 1;
    }
    SendUnauthorized(fd, "unknown or missing token");
    return false;
}

/* 音频上行（契约 docs/contracts/voice-channel.md）：GET /audio 应答 200、
 * application/octet-stream、无 Content-Length，正文是固定的录音，分小段流式送出，
 * 送完关连接。段与段之间停 10 毫秒，模拟麦克风的实时性。 */
static void ServeUplinkAudio(int fd)
{
    static const char head[] =
        "HTTP/1.1 200 OK\r\n"
        "Content-Type: application/octet-stream\r\n"
        "Connection: close\r\n"
        "\r\n";
    if (!SendAll(fd, head, sizeof(head) - 1)) {
        return;
    }
    struct timeval timeout = { .tv_sec = AUDIO_STREAM_TIMEOUT_SEC, .tv_usec = 0 };
    (void)setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));
    VC_SNAPSHOT_LOG("audio uplink: streaming %zu bytes", kUplinkPcmSize);
    const size_t step = 1024; /* 每段 64 毫秒的音频，流式送出 */
    for (size_t at = 0; at < kUplinkPcmSize; at += step) {
        const size_t count = (kUplinkPcmSize - at < step) ? kUplinkPcmSize - at : step;
        if (!SendAll(fd, kUplinkPcm + at, count)) {
            VC_SNAPSHOT_LOG("audio uplink: stopped at %zu bytes", at);
            return;
        }
        usleep(10000); /* 每秒约 100 段：2.1 秒送完，模拟麦克风的实时性 */
    }
    VC_SNAPSHOT_LOG("audio uplink: done");
}

/* 音频下行（契约同上）：POST /speech 收完整的正文后应答 200。虚拟摄像头不播放，
 * 把收到的字节数写进日志——控制中枢侧据此核对「回复语音被发送到有扬声器的虚拟摄像头」。 */
static void ServeReplySpeech(int fd, char *head, size_t headLen)
{
    const size_t contentLength = RequestContentLength(head, headLen);
    /* 请求头后面可能已经跟着正文的开头（一次 recv 读过了头） */
    const char *end = memmem(head, headLen, "\r\n\r\n", 4);
    size_t received = 0;
    if (end != NULL) {
        const size_t already = headLen - (size_t)(end - head) - 4;
        received += already;
    }
    char chunk[4096];
    while (received < contentLength) {
        const ssize_t n = recv(fd, chunk, sizeof(chunk), 0);
        if (n <= 0) {
            break;
        }
        received += (size_t)n;
    }
    VC_SNAPSHOT_LOG("speech downlink: received %zu of %zu bytes", received, contentLength);
    if (received < contentLength) {
        static const char body[] = "incomplete body\n";
        SendResponse(fd, "400 Bad Request", "text/plain", body, sizeof(body) - 1);
        return;
    }
    SendResponse(fd, "200 OK", "text/plain", "", 0);
}

static void ServeSnapshot(int fd)
{
    char head[REQUEST_HEAD_MAX];
    size_t headLen = ReadRequestHead(fd, head, sizeof(head));
    /* 先校验请求方，再看路径和方法：没有通过校验的请求不透露接口的其他信息 */
    if (!RequestIsAuthorized(fd, head, headLen)) {
        return;
    }
    if (IsPostFor(head, headLen, SPEECH_PATH)) {
        ServeReplySpeech(fd, head, headLen);
        return;
    }
    if (IsGetFor(head, headLen, AUDIO_PATH)) {
        ServeUplinkAudio(fd);
        return;
    }
    if (headLen < 4 || (memcmp(head, "GET ", 4) != 0 && memcmp(head, "POST ", 5) != 0)) {
        static const char body[] = "only GET and POST are supported\n";
        SendResponse(fd, "405 Method Not Allowed", "text/plain", body, sizeof(body) - 1);
    } else if (IsGetFor(head, headLen, SNAPSHOT_PATH)) {
        SendResponse(fd, "200 OK", "image/jpeg", kSnapshotJpeg, kSnapshotJpegSize);
    } else if (memcmp(head, "POST ", 5) == 0) {
        /* POST 但路径不是 /speech（上面已处理）：取图接口只支持 GET，按契约
         * 应答 405。放行 POST 时这里曾被顺带改成 404，中转预演
         * （check_snapshot.py）抓到后改回（取图契约第 4 节：方法不是 GET → 405）。 */
        static const char body[] = "snapshot only supports GET\n";
        SendResponse(fd, "405 Method Not Allowed", "text/plain", body, sizeof(body) - 1);
    } else {
        static const char body[] = "not found\n";
        SendResponse(fd, "404 Not Found", "text/plain", body, sizeof(body) - 1);
    }
}

static void *SnapshotServerLoop(void *arg)
{
    const char *bindIp = arg;
    int listenFd = socket(AF_INET, SOCK_STREAM, 0);
    if (listenFd < 0) {
        VC_SNAPSHOT_LOG("socket error: %s", strerror(errno));
        return NULL;
    }
    int reuse = 1;
    (void)setsockopt(listenFd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));

    struct sockaddr_in addr;
    (void)memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(VC_SNAPSHOT_PORT);
    if (inet_pton(AF_INET, bindIp, &addr.sin_addr) != 1) {
        VC_SNAPSHOT_LOG("监听地址不是 IPv4 地址：%s", bindIp);
        close(listenFd);
        return NULL;
    }
    if (bind(listenFd, (struct sockaddr *)&addr, sizeof(addr)) != 0 || listen(listenFd, 4) != 0) {
        VC_SNAPSHOT_LOG("监听 %s:%d 失败，取图接口不可用（协议功能不受影响）：%s", bindIp,
            VC_SNAPSHOT_PORT, strerror(errno));
        close(listenFd);
        return NULL;
    }
    printf("virtual_camera[SnapshotServer] listening on %s:%d\n", bindIp, VC_SNAPSHOT_PORT);

    /* 一次处理一个连接：抓拍图只有几十 KB，串行处理足够，不必再开线程 */
    for (;;) {
        int fd = accept(listenFd, NULL, NULL);
        if (fd < 0) {
            if (errno != EINTR) {
                VC_SNAPSHOT_LOG("accept error: %s", strerror(errno));
            }
            continue;
        }
        struct timeval timeout = { .tv_sec = IO_TIMEOUT_SEC, .tv_usec = 0 };
        (void)setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
        (void)setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));
        ServeSnapshot(fd);
        (void)shutdown(fd, SHUT_WR);
        close(fd);
    }
    return NULL;
}

int StartSnapshotServer(const char *bindIp)
{
    pthread_t thread;
    if (pthread_create(&thread, NULL, SnapshotServerLoop, (void *)bindIp) != 0) {
        VC_SNAPSHOT_LOG("create thread error: %s", strerror(errno));
        return -1;
    }
    (void)pthread_detach(thread);
    return 0;
}
