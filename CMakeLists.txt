cmake_minimum_required(VERSION 3.16)

# Which board in boards/ to build for:  idf.py -DBOARD=<name> build
set(BOARD "ai_thinker_cam" CACHE STRING "Board directory under boards/")
if(NOT EXISTS "${CMAKE_CURRENT_LIST_DIR}/boards/${BOARD}")
    message(FATAL_ERROR "Unknown BOARD '${BOARD}', see boards/")
endif()

# app/ = this project's logic, boards/<BOARD>/ = hardware, components/ = shared
set(EXTRA_COMPONENT_DIRS "app" "boards/${BOARD}")

# Config layers: common -> board -> app -> local secrets (untracked)
set(SDKCONFIG_DEFAULTS "sdkconfig.defaults" "boards/${BOARD}/sdkconfig.defaults")
if(EXISTS "${CMAKE_CURRENT_LIST_DIR}/app/sdkconfig.defaults")
    list(APPEND SDKCONFIG_DEFAULTS "app/sdkconfig.defaults")
endif()
if(EXISTS "${CMAKE_CURRENT_LIST_DIR}/sdkconfig.defaults.local")
    list(APPEND SDKCONFIG_DEFAULTS "sdkconfig.defaults.local")
endif()
# Keep the generated sdkconfig inside the build dir so each board's build is separate
set(SDKCONFIG "${CMAKE_BINARY_DIR}/sdkconfig")

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(esp32CameraServer)
