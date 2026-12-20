set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

file(GLOB_RECURSE DEPS_SRCS
    ${CMAKE_CURRENT_SOURCE_DIR}/../deps/halpp/src/halpp/display/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../deps/halpp/src/halpp/gpio/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../deps/halpp/src/halpp/i2c/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../deps/halpp/src/halpp/ledc/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../deps/halpp/src/halpp/led_strip/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../deps/halpp/src/halpp/network/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../deps/halpp/src/halpp/segmented/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../deps/halpp/src/halpp/buzzer/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../deps/happy/src/*.cpp
)

file(GLOB_RECURSE MAIN_SRCS
    ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/*.cpp
)

set(PROJECT_SOURCES ${MAIN_SRCS} ${DEPS_SRCS})

idf_component_register(
    SRCS ${PROJECT_SOURCES}
    INCLUDE_DIRS "."
    REQUIRES espbase led_strip esp_hw_support esp_driver_i2s esp_driver_ledc esp_netif esp_wifi esp_lcd esp_https_ota esp_driver_tsens wpa_supplicant)

target_include_directories(${COMPONENT_LIB} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../src
    ${CMAKE_CURRENT_SOURCE_DIR}/../deps/halpp/src
    ${CMAKE_CURRENT_SOURCE_DIR}/../deps/happy/src
)

target_compile_options(${COMPONENT_LIB} PRIVATE -Wall -W -Wextra -Wunused)
# set_target_properties(${COMPONENT_LIB} PROPERTIES UNITY_BUILD ON)