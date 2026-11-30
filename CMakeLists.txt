cmake_minimum_required(VERSION 3.21)

project(MotionTimelineWorkbench
    VERSION 0.1.0
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets MultimediaWidgets)

add_executable(motion-timeline WIN32
    src/main.cpp
    src/main_window.cpp
    src/main_window.h
    src/mlt_runtime.cpp
    src/mlt_runtime.h
)

target_link_libraries(motion-timeline
    PRIVATE
        Qt6::Widgets
        Qt6::MultimediaWidgets

)

if(MSVC)
    target_compile_options(motion-timeline PRIVATE /W4 /permissive-)
else()
    target_compile_options(motion-timeline PRIVATE -Wall -Wextra -Wpedantic)
endif()


