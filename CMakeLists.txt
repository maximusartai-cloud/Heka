cmake_minimum_required(VERSION 3.15)
project(Heka CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(heka WIN32 src/heka.cpp)

if(WIN32)
    target_link_libraries(heka PRIVATE winhttp shell32 user32 advapi32 winmm urlmon wininet ws2_32)
endif()
