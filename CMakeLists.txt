cmake_minimum_required(VERSION 3.15)
project(Heka CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(heka WIN32 src/heka.cpp)

if(WIN32)
    target_link_libraries(heka PRIVATE winhttp shell32 user32 advapi32 winmm urlmon wininet)
endif()

option(HEKA_BUILD_UI "Build the Qt 6 desktop interface (heka-ui)" ON)
if(HEKA_BUILD_UI)
    find_package(Qt6 QUIET COMPONENTS Widgets Network)
    if(Qt6_FOUND)
        add_subdirectory(ui)
    else()
        message(STATUS "Qt 6 not found - building the voice engine only (heka-ui skipped)")
    endif()
endif()
