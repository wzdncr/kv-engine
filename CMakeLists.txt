cmake_minimum_required(VERSION 3.10)
project(kv_engine CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Windows 控制台默认是 GBK，源码是 UTF-8。
# 让 g++ 把字符串常量编译成 GBK，控制台就能正常显示中文。
if(MINGW)
    add_compile_options(-fexec-charset=GBK)
endif()


add_library(kv_engine_lib src/kv_engine.cpp src/wal.cpp src/sstable.cpp)


target_include_directories(kv_engine_lib PUBLIC include)

add_executable(kv_engine_test test/test_main.cpp)
target_link_libraries(kv_engine_test PRIVATE kv_engine_lib)
add_executable(sstable_test test/test_sstable.cpp)
target_link_libraries(sstable_test PRIVATE kv_engine_lib)
add_executable(flush_test test/test_flush.cpp)
target_link_libraries(flush_test PRIVATE kv_engine_lib)

add_executable(bench bench/bench.cpp)
target_link_libraries(bench PRIVATE kv_engine_lib)
