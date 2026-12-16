cmake_minimum_required(VERSION 3.18)
project(pe_snow CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -O2 -fvisibility=hidden -Wall")

add_library(pe_snow SHARED
    src/mem.cpp
    src/il2cpp.cpp
    src/esp.cpp
    src/overlay.cpp
    src/main.cpp)

target_include_directories(pe_snow PRIVATE include)
target_link_libraries(pe_snow log android EGL GLESv3)
