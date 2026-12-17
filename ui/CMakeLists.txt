cmake_minimum_required(VERSION 3.16)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Network)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

qt_add_executable(heka-ui WIN32
    src/main.cpp
    resources.qrc
)

target_include_directories(heka-ui PRIVATE src)
target_link_libraries(heka-ui PRIVATE Qt6::Widgets Qt6::Network)
