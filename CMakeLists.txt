cmake_minimum_required(VERSION 3.16)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(lock001_wifi_bridge)

if(NOT IDF_TARGET STREQUAL "esp32")
    message(FATAL_ERROR "This Ethernet implementation requires the classic esp32 target")
endif()
