# The PC tools (fatxtool, fatxgui) and the host tests, on Linux or Windows.
# The Xbox app itself builds with XBpartitioner.sln and the RXDK.
#
#   cmake -B build/pc -DCMAKE_BUILD_TYPE=Release
#   cmake --build build/pc -j
#   ctest --test-dir build/pc

cmake_minimum_required(VERSION 3.16)
project(xbpartitioner_pc_tools LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(FATX_BUILD_GUI "Build fatxgui (Qt 6 on Linux)" ON)
option(FATX_BUILD_TESTS "Build the host tests (Google Test)" ON)

if(MSVC)
    add_compile_options(/W4 /utf-8)
    add_compile_definitions(_CRT_SECURE_NO_WARNINGS)
else()
    add_compile_options(-Wall -Wextra -Wno-sign-compare -Wno-missing-field-initializers)
endif()

if(WIN32)
    set(FATX_PLATFORM windows)
else()
    set(FATX_PLATFORM linux)
    add_compile_definitions(_FILE_OFFSET_BITS=64) # Also on 32 bit systems
endif()

# ---- The FATX code shared by the Xbox app, fatxtool, fatxgui and the tests

add_library(fatxcore STATIC
    src/partition.cpp
    src/fatx_check.cpp
    src/fatx_format.cpp
    src/fatx_resize.cpp
    tools/fatxtool/fatx_writer.cpp
    tools/fatxtool/fatx_recluster.cpp
    tools/fatxtool/fatx_trim.cpp
    tools/fatxtool/fatx_folder.cpp
    tools/fatxtool/fatx_import.cpp
    tools/fatxtool/fatx_edit.cpp
    tools/fatxtool/pc_image.cpp
    tools/fatxtool/xbox_hdd_format.cpp
    tools/fatxtool/platform_${FATX_PLATFORM}.cpp
    tools/fatxtool/physical_disk_${FATX_PLATFORM}.cpp
)
target_include_directories(fatxcore PUBLIC src tools/fatxtool)

# ---- fatxtool

add_executable(fatxtool tools/fatxtool/fatxtool.cpp)
target_link_libraries(fatxtool PRIVATE fatxcore)
if(MSVC)
    target_sources(fatxtool PRIVATE tools/fatxtool/fatxtool.manifest)
endif()
install(TARGETS fatxtool RUNTIME DESTINATION bin)

# ---- fatxgui's core: what's open, the commands and their jobs, the browser's
# panes. The windows are Win32 on Windows (fatxgui.sln), Qt here.

add_library(fatxgui_core STATIC
    tools/fatxgui/activity_log.cpp
    tools/fatxgui/browser_pane.cpp
    tools/fatxgui/browser_rules.cpp
    tools/fatxgui/check_commands.cpp
    tools/fatxgui/dialogs.cpp
    tools/fatxgui/drive_choice.cpp
    tools/fatxgui/drive_survey.cpp
    tools/fatxgui/drive_survey_${FATX_PLATFORM}.cpp
    tools/fatxgui/edit_commands.cpp
    tools/fatxgui/extract_command.cpp
    tools/fatxgui/fatx_pane.cpp
    tools/fatxgui/file_preview.cpp
    tools/fatxgui/format_drive_command.cpp
    tools/fatxgui/format_xbox_command.cpp
    tools/fatxgui/import_command.cpp
    tools/fatxgui/job_runner.cpp
    tools/fatxgui/local_folder.cpp
    tools/fatxgui/local_pane.cpp
    tools/fatxgui/make_image_command.cpp
    tools/fatxgui/name_rules.cpp
    tools/fatxgui/open_commands.cpp
    tools/fatxgui/part_actions.cpp
    tools/fatxgui/recluster_commands.cpp
    tools/fatxgui/resize_commands.cpp
    tools/fatxgui/stock_layout.cpp
    tools/fatxgui/text.cpp
    tools/fatxgui/trim_commands.cpp
    tools/fatxgui/workspace.cpp
)
target_include_directories(fatxgui_core PUBLIC tools/fatxgui)
target_link_libraries(fatxgui_core PUBLIC fatxcore)
find_package(Threads REQUIRED)
target_link_libraries(fatxgui_core PUBLIC Threads::Threads)

# ---- fatxgui's Qt windows (Linux; Windows builds the Win32 ones)

if(FATX_BUILD_GUI AND NOT WIN32)
    find_package(Qt6 REQUIRED COMPONENTS Widgets)
    add_executable(fatxgui
        tools/fatxgui/qt/desktop.cpp
        tools/fatxgui/qt/file_browser.cpp
        tools/fatxgui/qt/main.cpp
        tools/fatxgui/qt/main_window.cpp
        tools/fatxgui/qt/pane_view.cpp
        tools/fatxgui/qt/qt_dialogs.cpp
    )
    target_include_directories(fatxgui PRIVATE tools/fatxgui/qt)
    target_link_libraries(fatxgui PRIVATE fatxgui_core Qt6::Widgets)
    install(TARGETS fatxgui RUNTIME DESTINATION bin)
endif()

# ---- Tests

if(FATX_BUILD_TESTS)
    find_package(GTest REQUIRED)
    enable_testing()
    add_executable(partition_tests
        tests/partition_tests.cpp
        tests/fatx_tests.cpp
        tests/fatx_large_volume_tests.cpp
        tests/fatx_resize_tests.cpp
        tests/fatx_recluster_tests.cpp
        tests/fatx_trim_tests.cpp
        tests/pc_disk_tests.cpp
        tests/fatx_format_tests.cpp
        tests/partition_format_tests.cpp
        tests/partition_set_tests.cpp
        tests/drive_selection_tests.cpp
        tests/partition_table_changes_tests.cpp
        tests/filesystem_cache_tests.cpp
        tests/settings_tests.cpp
        tests/partition_table_session_tests.cpp
        tests/partition_status_tests.cpp
        tests/typed_number_tests.cpp
        tests/fatx_check_report_tests.cpp
        tests/fatx_folder_tests.cpp
        tests/fatx_import_tests.cpp
        tests/fatx_edit_tests.cpp
        tests/local_folder_tests.cpp
        tests/drive_survey_tests.cpp
        tests/xbox_hdd_format_tests.cpp
        tests/stock_layout_tests.cpp
        tests/job_runner_tests.cpp
        tests/fatx_pane_tests.cpp
        tests/platform_tests.cpp
        # The Xbox app's own code that runs on a PC too
        src/partition_format.cpp
        src/partition_status.cpp
        src/typed_number.cpp
        src/fatx_check_report.cpp
        src/partition_table_changes.cpp
        src/filesystem_cache.cpp
        src/settings.cpp
        src/partition_table_session.cpp
        src/drive_selection.cpp
    )
    target_link_libraries(partition_tests PRIVATE fatxgui_core GTest::gtest_main)
    if(NOT MSVC)
        target_compile_options(partition_tests PRIVATE -Wno-unused-function)
    endif()
    add_test(NAME partition_tests COMMAND partition_tests)
endif()
