cmake_minimum_required(VERSION 3.5.0)
project(hub_process)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 产物 libhub_process.so：改权限、启动/停止 Agent 进程
add_library(hub_process SHARED hub_process.cpp)
target_link_libraries(hub_process PUBLIC libace_napi.z.so)
