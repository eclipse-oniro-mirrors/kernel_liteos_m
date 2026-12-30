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

#include "iotc_kv_backend.h"
/* 移植适配（见 docs/porting-notes.md）：根目录改为运行期可配（IotcKvGetRootDir），
 * 编译期 IOTC_KV_ROOT_DIR 仅作默认值保留。 */
#include "iotc_kv_root.h"

#include <atomic>
#include <cerrno>
#include <climits>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <new>
#include <string>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#ifndef IOTC_KV_ROOT_DIR
#define IOTC_KV_ROOT_DIR "/storage/data/iot_management"
#endif

#ifndef O_CLOEXEC
#define O_CLOEXEC 0
#endif

#ifndef O_NOFOLLOW
#define O_NOFOLLOW 0
#endif

namespace OHOS {
namespace IotcManagement {
namespace {

constexpr mode_t KV_DIRECTORY_MODE = 0700;
constexpr mode_t KV_FILE_MODE = 0600;
std::atomic<uint32_t> g_tempSequence {0};

struct PosixContext {
    std::string directory;
};

bool IsSafeName(const char *name)
{
    if (name == nullptr || name[0] == '\0' || std::strcmp(name, ".") == 0 || std::strcmp(name, "..") == 0) {
        return false;
    }
    for (const unsigned char *p = reinterpret_cast<const unsigned char *>(name); *p != '\0'; ++p) {
        if (*p == '/' || *p == '\\' || *p < 0x20 || *p == 0x7f) {
            return false;
        }
    }
    return true;
}

int32_t EnsureDirectory(const std::string &path)
{
    if (path.empty() || path[0] != '/') {
        return IOTC_KV_BACKEND_INVALID_ARGUMENT;
    }
    std::string current;
    size_t begin = 1;
    while (begin <= path.size()) {
        size_t end = path.find('/', begin);
        std::string part = path.substr(begin, end == std::string::npos ? std::string::npos : end - begin);
        if (!part.empty()) {
            current += "/" + part;
            struct stat info {};
            if (lstat(current.c_str(), &info) == 0) {
                if (!S_ISDIR(info.st_mode) || S_ISLNK(info.st_mode)) {
                    return IOTC_KV_BACKEND_IO_ERROR;
                }
            } else if (errno == ENOENT) {
                if (mkdir(current.c_str(), KV_DIRECTORY_MODE) != 0 && errno != EEXIST) {
                    return IOTC_KV_BACKEND_IO_ERROR;
                }
            } else {
                return IOTC_KV_BACKEND_IO_ERROR;
            }
        }
        if (end == std::string::npos) {
            break;
        }
        begin = end + 1;
    }
    if (chmod(path.c_str(), KV_DIRECTORY_MODE) != 0) {
        return IOTC_KV_BACKEND_IO_ERROR;
    }
    return IOTC_KV_BACKEND_OK;
}

bool BuildPath(const PosixContext *context, const char *key, std::string &path)
{
    if (context == nullptr || !IsSafeName(key)) {
        return false;
    }
    path = context->directory + "/" + key;
    return path.size() < PATH_MAX;
}

int32_t WriteAll(int fd, const uint8_t *value, uint32_t valueLen)
{
    uint32_t offset = 0;
    while (offset < valueLen) {
        ssize_t written = write(fd, value + offset, valueLen - offset);
        if (written < 0 && errno == EINTR) {
            continue;
        }
        if (written <= 0) {
            return IOTC_KV_BACKEND_IO_ERROR;
        }
        offset += static_cast<uint32_t>(written);
    }
    return IOTC_KV_BACKEND_OK;
}

int32_t PosixInit(const char *tag, void **context)
{
    if (context == nullptr || !IsSafeName(tag)) {
        return IOTC_KV_BACKEND_INVALID_ARGUMENT;
    }
    *context = nullptr;
    /* 移植适配：原来为固定编译期目录，改为运行期可配置。 */
    const std::string root = IotcKvGetRootDir();
    int32_t result = EnsureDirectory(root);
    if (result != IOTC_KV_BACKEND_OK) {
        return result;
    }
    auto *posixContext = new (std::nothrow) PosixContext;
    if (posixContext == nullptr) {
        return IOTC_KV_BACKEND_IO_ERROR;
    }
    posixContext->directory = root + "/" + tag;
    if (posixContext->directory.size() >= PATH_MAX) {
        delete posixContext;
        return IOTC_KV_BACKEND_INVALID_ARGUMENT;
    }
    result = EnsureDirectory(posixContext->directory);
    if (result != IOTC_KV_BACKEND_OK) {
        delete posixContext;
        return result;
    }
    *context = posixContext;
    return IOTC_KV_BACKEND_OK;
}

void PosixDeInit(void *context)
{
    delete static_cast<PosixContext *>(context);
}

int32_t PosixSet(void *context, const char *key, const uint8_t *value, uint32_t valueLen)
{
    if (value == nullptr && valueLen != 0) {
        return IOTC_KV_BACKEND_INVALID_ARGUMENT;
    }
    std::string path;
    if (!BuildPath(static_cast<PosixContext *>(context), key, path)) {
        return IOTC_KV_BACKEND_INVALID_ARGUMENT;
    }

    std::string tempPath;
    int fd = -1;
    for (uint32_t attempt = 0; attempt < 4 && fd < 0; ++attempt) {
        tempPath = path + ".tmp." + std::to_string(static_cast<long long>(getpid())) + "." +
            std::to_string(g_tempSequence.fetch_add(1));
        fd = open(tempPath.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC | O_NOFOLLOW, KV_FILE_MODE);
        if (fd < 0 && errno != EEXIST) {
            return IOTC_KV_BACKEND_IO_ERROR;
        }
    }
    if (fd < 0) {
        return IOTC_KV_BACKEND_IO_ERROR;
    }

    int32_t result = WriteAll(fd, value, valueLen);
    if (result == IOTC_KV_BACKEND_OK && fchmod(fd, KV_FILE_MODE) != 0) {
        result = IOTC_KV_BACKEND_IO_ERROR;
    }
    if (result == IOTC_KV_BACKEND_OK && fsync(fd) != 0 && errno != EINVAL && errno != EROFS) {
        result = IOTC_KV_BACKEND_IO_ERROR;
    }
    if (close(fd) != 0 && result == IOTC_KV_BACKEND_OK) {
        result = IOTC_KV_BACKEND_IO_ERROR;
    }
    if (result == IOTC_KV_BACKEND_OK && rename(tempPath.c_str(), path.c_str()) != 0) {
        result = IOTC_KV_BACKEND_IO_ERROR;
    }
    if (result != IOTC_KV_BACKEND_OK) {
        (void)unlink(tempPath.c_str());
    }
    return result;
}

int32_t PosixGetLen(void *context, const char *key, uint32_t *valueLen)
{
    if (valueLen == nullptr) {
        return IOTC_KV_BACKEND_INVALID_ARGUMENT;
    }
    *valueLen = 0;
    std::string path;
    if (!BuildPath(static_cast<PosixContext *>(context), key, path)) {
        return IOTC_KV_BACKEND_INVALID_ARGUMENT;
    }
    struct stat info {};
    if (lstat(path.c_str(), &info) != 0) {
        return errno == ENOENT ? IOTC_KV_BACKEND_NOT_FOUND : IOTC_KV_BACKEND_IO_ERROR;
    }
    if (!S_ISREG(info.st_mode) || S_ISLNK(info.st_mode) || info.st_size < 0 ||
        static_cast<uint64_t>(info.st_size) > UINT32_MAX) {
        return IOTC_KV_BACKEND_IO_ERROR;
    }
    *valueLen = static_cast<uint32_t>(info.st_size);
    return IOTC_KV_BACKEND_OK;
}

int32_t PosixGet(void *context, const char *key, uint8_t *value, uint32_t *valueLen)
{
    if (valueLen == nullptr) {
        return IOTC_KV_BACKEND_INVALID_ARGUMENT;
    }
    uint32_t requiredLen = 0;
    int32_t result = PosixGetLen(context, key, &requiredLen);
    if (result != IOTC_KV_BACKEND_OK) {
        return result;
    }
    if (*valueLen < requiredLen || (requiredLen != 0 && value == nullptr)) {
        *valueLen = requiredLen;
        return IOTC_KV_BACKEND_BUFFER_TOO_SMALL;
    }
    std::string path;
    if (!BuildPath(static_cast<PosixContext *>(context), key, path)) {
        return IOTC_KV_BACKEND_INVALID_ARGUMENT;
    }
    int fd = open(path.c_str(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
    if (fd < 0) {
        return errno == ENOENT ? IOTC_KV_BACKEND_NOT_FOUND : IOTC_KV_BACKEND_IO_ERROR;
    }
    uint32_t offset = 0;
    while (offset < requiredLen) {
        ssize_t readLen = read(fd, value + offset, requiredLen - offset);
        if (readLen < 0 && errno == EINTR) {
            continue;
        }
        if (readLen <= 0) {
            result = IOTC_KV_BACKEND_IO_ERROR;
            break;
        }
        offset += static_cast<uint32_t>(readLen);
    }
    if (close(fd) != 0 && result == IOTC_KV_BACKEND_OK) {
        result = IOTC_KV_BACKEND_IO_ERROR;
    }
    *valueLen = result == IOTC_KV_BACKEND_OK ? offset : 0;
    return result;
}

int32_t PosixDelete(void *context, const char *key)
{
    std::string path;
    if (!BuildPath(static_cast<PosixContext *>(context), key, path)) {
        return IOTC_KV_BACKEND_INVALID_ARGUMENT;
    }
    if (unlink(path.c_str()) != 0) {
        return errno == ENOENT ? IOTC_KV_BACKEND_NOT_FOUND : IOTC_KV_BACKEND_IO_ERROR;
    }
    return IOTC_KV_BACKEND_OK;
}

const IotcKvBackendOps POSIX_OPS = {
    PosixInit,
    PosixDeInit,
    PosixSet,
    PosixGet,
    PosixGetLen,
    PosixDelete,
};

} // namespace

const IotcKvBackendOps &GetIotcKvBackendOps()
{
    return POSIX_OPS;
}

/* 移植新增（见 docs/porting-notes.md）：给 InitDevice 用的根目录预检。 */
int32_t IotcKvPrepareRootDir()
{
    return EnsureDirectory(IotcKvGetRootDir());
}

} // namespace IotcManagement
} // namespace OHOS
