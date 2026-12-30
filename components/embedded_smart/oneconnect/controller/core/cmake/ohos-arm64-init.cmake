# 面向控制中枢的 arm64 构建配置（OpenHarmony 6.1.0.31 native SDK，API 23）。
# 这是传给 cmake -C 的初始化缓存文件，命令见 README.md 与 CMakeLists.txt 头部注释：
#
#   "<SDK>/build-tools/cmake/bin/cmake.exe" -S oneconnect_core \
#       -B controller/core/build/ohos-arm64 -G Ninja \
#       -C controller/core/cmake/ohos-arm64-init.cmake
#   "<SDK>/build-tools/cmake/bin/cmake.exe" --build controller/core/build/ohos-arm64
#
# SDK 路径经环境变量 OHOS_SDK_HOME 传入（指向含 23/native 的 SDK 根目录），
# 未设置时直接报错——不再把本机绝对路径写进仓库。
if(NOT DEFINED ENV{OHOS_SDK_HOME})
    message(FATAL_ERROR
        "请先设置环境变量 OHOS_SDK_HOME=<OpenHarmony SDK 根目录（含 23/native）>，"
        "例如 Windows 上：set OHOS_SDK_HOME=C:/Users/<用户名>/AppData/Local/OpenHarmony/Sdk")
endif()

set(CMAKE_TOOLCHAIN_FILE
    "$ENV{OHOS_SDK_HOME}/23/native/build/cmake/ohos.toolchain.cmake"
    CACHE FILEPATH "OpenHarmony native SDK toolchain")

set(OHOS_ARCH "arm64-v8a" CACHE STRING "target architecture")
set(OHOS_STL "c++_shared" CACHE STRING "use libc++ shared")
set(OHOS_PLATFORM_LEVEL "23" CACHE STRING "API level")

set(CMAKE_BUILD_TYPE "Debug" CACHE STRING "")

# 测试只跑在电脑上；控制中枢构建不带 googletest。
set(ONECONNECT_BUILD_TESTS OFF CACHE BOOL "")
