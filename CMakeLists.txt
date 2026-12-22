# The following five lines of boilerplate have to be in your project's
# CMakeLists in this exact order for cmake to work correctly
cmake_minimum_required(VERSION 3.22)

# Place sdkconfig inside each build directory for multi-config / CMake Presets support.
set(SDKCONFIG "${CMAKE_BINARY_DIR}/sdkconfig")

include($ENV{IDF_PATH}/tools/cmake/project.cmake)

list(APPEND EXTRA_COMPONENT_DIRS "deps")

project(dongley)

# --- Local Network OTA Target ---

# Fallback base version if not defined earlier in CMake
if(NOT PROJECT_VER)
    set(PROJECT_VER "1.0.0")
endif()

# Resolve the Python interpreter for OTA scripts: prefer ESP-IDF's venv (${PYTHON}),
# falling back to CMake's FindPython3 if not defined. Avoid hardcoding `python3`,
# which bypasses Windows venvs (which only ship `python.exe`) and hits system/MSYS2 Python.
if(DEFINED PYTHON AND NOT PYTHON STREQUAL "")
    set(_OTA_PYTHON "${PYTHON}")
else()
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    set(_OTA_PYTHON "${Python3_EXECUTABLE}")
endif()

add_custom_target(ota
    DEPENDS app
    COMMAND "${_OTA_PYTHON}" -u "${CMAKE_SOURCE_DIR}/deps/happy/scripts/ota_push.py"
        --bin "${CMAKE_BINARY_DIR}/${CMAKE_PROJECT_NAME}.bin"
        --project "${CMAKE_PROJECT_NAME}"
        --base-version "${PROJECT_VER}"
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
    COMMENT "Building and pushing OTA update to ESP32..."
    USES_TERMINAL
)

add_custom_target(ota_manager
    COMMAND "${_OTA_PYTHON}" -u "${CMAKE_SOURCE_DIR}/deps/happy/scripts/ota_manager/cli.py"
        --project-name "${CMAKE_PROJECT_NAME}"
        --bin "${CMAKE_BINARY_DIR}/${CMAKE_PROJECT_NAME}.bin"
        --project "${CMAKE_PROJECT_NAME}"
        --base-version "${PROJECT_VER}"
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
    COMMENT "Starting HAPPY OTA Manager dashboard..."
    USES_TERMINAL
)