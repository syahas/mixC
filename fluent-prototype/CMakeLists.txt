cmake_minimum_required(VERSION 3.21)
project(MotionTimelineFluent LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets Multimedia Svg Xml)
set(fluent_source "${CMAKE_CURRENT_SOURCE_DIR}/vendor/QFluentWidgets/src/core")
if(NOT EXISTS "${fluent_source}/Widgets/Button.cpp")
    message(FATAL_ERROR "Fetch the pinned QFluentWidgets source as described in README.md.")
endif()

# The selected controls need no frameless helper, qmsetup, or legacy Qt codec API.
set(fluent_compat "${CMAKE_CURRENT_BINARY_DIR}/fluent-compat")
file(MAKE_DIRECTORY "${fluent_compat}")
set(fluent_sources)
foreach(source IN ITEMS QFluentWidgets.cpp Common/Config.cpp Common/StyleSheet.cpp)
    get_filename_component(name "${source}" NAME)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${fluent_source}/${source}")
    file(READ "${fluent_source}/${source}" contents)
    string(REPLACE "#include <QtCore5Compat/QTextCodec>" "" contents "${contents}")
    file(CONFIGURE OUTPUT "${fluent_compat}/${name}" CONTENT "${contents}" @ONLY)
    list(APPEND fluent_sources "${fluent_compat}/${name}")
endforeach()

add_library(fluent_workbench OBJECT
    src/main_window.cpp src/main_window.h src/mlt_runtime.cpp src/mlt_runtime.h
    src/timeline_model.cpp src/timeline_model.h src/project_file.cpp src/project_file.h
    src/asset_catalog.cpp src/asset_catalog.h
    ${fluent_sources}
    "${fluent_source}/QFluentWidgets.h"
    "${fluent_source}/Common/Config.h"
    "${fluent_source}/Common/StyleSheet.h"
    "${fluent_source}/Common/Icon.h"
    "${fluent_source}/Common/Icon.cpp"
    "${fluent_source}/Widgets/Button.h"
    "${fluent_source}/Widgets/Button.cpp"
    "${fluent_source}/qfluentwidgets.qrc"
)
target_include_directories(fluent_workbench PUBLIC "${fluent_source}" "${fluent_source}/Common")
target_link_libraries(fluent_workbench PUBLIC Qt6::Widgets Qt6::Multimedia Qt6::Svg Qt6::Xml)

add_executable(motion-timeline-fluent WIN32 src/main.cpp)
target_link_libraries(motion-timeline-fluent PRIVATE fluent_workbench)
