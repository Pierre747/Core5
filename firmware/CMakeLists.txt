# CORE5 for the M5Stack Tab5 (ESP32-P4), ESP-IDF 5.5 or later.
# The screens and the application are the simulator's (../src); LVGL is the
# repository's submodule (../lvgl), configured by ../lv_conf.h, which loads
# lv_conf_tab5.h here when built for the Tab5.
cmake_minimum_required(VERSION 3.16)
list(APPEND EXTRA_COMPONENT_DIRS ${CMAKE_CURRENT_LIST_DIR}/../lvgl)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(core5_tab5)
