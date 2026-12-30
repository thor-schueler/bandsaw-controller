# Runs the real firmware code on a PC against a simulated bandsaw. See README.md.
cmake_minimum_required(VERSION 3.25)
project(bandsaw_controller_tests CXX)

if(MSVC)
  message(FATAL_ERROR "The firmware uses features that Visual C++ does not have. Use GCC, see README.md.")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Two libraries are downloaded once, into the build folder: doctest, which runs the tests, and the library for the input
# expander. The version of the latter must be the same as in sketch.yaml.
set(DOCTEST_VERSION 2.5.3)
set(PCF8575_VERSION 2.0.1)
file(STRINGS ../sketch.yaml PCF8575_LINE REGEX "PCF8575 library")
if(NOT PCF8575_LINE MATCHES "\\(${PCF8575_VERSION}\\)")
  message(FATAL_ERROR "sketch.yaml has another version of the PCF8575 library than test/CMakeLists.txt: ${PCF8575_LINE}")
endif()

# The hash makes sure that these are the right files. The certificate of the server does not add anything to that, and
# some versions of CMake for Windows cannot check it because they do not find the certificates of the system.
function(download url name hash)
  file(DOWNLOAD ${url} ${CMAKE_BINARY_DIR}/libraries/${name} EXPECTED_HASH SHA256=${hash} TLS_VERIFY OFF)
endfunction()
download(https://raw.githubusercontent.com/doctest/doctest/v${DOCTEST_VERSION}/doctest/doctest.h doctest.h
  cfd518a3ef90f67e1f3ba514df23fb3627437de1a2feeba78cf5062a40021421)
download(https://raw.githubusercontent.com/xreef/PCF8575_library/v${PCF8575_VERSION}/PCF8575.h PCF8575.h
  f4f4f1c866bca8ccd7385248575d2726c99ccdbb4d1530949437d65f2beb25b4)
download(https://raw.githubusercontent.com/xreef/PCF8575_library/v${PCF8575_VERSION}/PCF8575.cpp PCF8575.cpp
  f4dee4fd1fb6cc0ce78dbf4a86acdab3d50e4c7c7990fed24826bbcde9b17faf)

# build_number.py writes this file for the firmware. The tests do not depend on what is in it.
file(CONFIGURE OUTPUT generated/version_build.h CONTENT "#pragma once
#define FW_GIT_BUILD_NUMBER 7
#define FW_GIT_BUILD_COMMIT \"abc1234\"
")

# All of the firmware is built, exactly as it is flashed. Only the Arduino and ESP32 headers are replaced.
cmake_path(GET CMAKE_CURRENT_SOURCE_DIR PARENT_PATH FIRMWARE_DIR)
file(GLOB_RECURSE FIRMWARE_SOURCES CONFIGURE_DEPENDS ${FIRMWARE_DIR}/src/*.cpp)
add_library(firmware OBJECT
  ${FIRMWARE_DIR}/main.cpp
  ${FIRMWARE_DIR}/version.cpp
  ${FIRMWARE_SOURCES}
  ${CMAKE_BINARY_DIR}/libraries/PCF8575.cpp)
target_include_directories(firmware PUBLIC fakes ${CMAKE_CURRENT_SOURCE_DIR})
target_include_directories(firmware SYSTEM PUBLIC ${CMAKE_BINARY_DIR}/libraries ${CMAKE_BINARY_DIR}/generated ${FIRMWARE_DIR})
target_compile_options(firmware PRIVATE -w -UNDEBUG)    # the Arduino build shows the warnings. Keep assert() on, like on the ESP32.
# On a PC, a program already has something called _start.
set_source_files_properties(${FIRMWARE_DIR}/src/display/alerts/alerts.cpp PROPERTIES COMPILE_DEFINITIONS _start=alerts_start)

add_executable(firmware_tests
  fakes/fakes.cpp
  fakes/lovyangfx.cpp
  support/simulator.cpp
  support/saw.cpp
  tests/main.cpp
  tests/test_startup.cpp
  tests/test_blade.cpp
  tests/test_homing.cpp
  tests/test_cutting.cpp
  tests/test_handwheel.cpp
  tests/test_motor_driver.cpp
  tests/test_emergency_stop.cpp
  tests/test_air_coolant_lights.cpp
  tests/test_alerts.cpp
  tests/test_settings_screen.cpp
  tests/test_feed_model.cpp
  tests/test_feed_setup.cpp
  tests/test_stored_settings.cpp
  tests/test_controls.cpp
  tests/test_status_bar.cpp
  tests/test_inputs.cpp
  tests/test_logger.cpp)
target_compile_options(firmware_tests PRIVATE -Wall -Wextra)
find_package(Threads REQUIRED)
target_link_libraries(firmware_tests PRIVATE firmware Threads::Threads)
if(MINGW)
  target_link_options(firmware_tests PRIVATE -static)
endif()

# Every test runs in a process of its own, because only a restart resets the global variables of the firmware.
enable_testing()
add_custom_command(TARGET firmware_tests POST_BUILD VERBATIM
  COMMAND firmware_tests --list-test-cases --reporters=xml --out=test_cases.xml
  COMMAND ${CMAKE_COMMAND} -DOUTPUT=add_tests.cmake "-DRUN=$<TARGET_PROPERTY:firmware_tests,CROSSCOMPILING_EMULATOR>;$<TARGET_FILE:firmware_tests>"
    -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/add_tests.cmake)
set_property(DIRECTORY APPEND PROPERTY TEST_INCLUDE_FILES ${CMAKE_BINARY_DIR}/add_tests.cmake)

# The two scripts for the version numbers
find_package(Python3 COMPONENTS Interpreter REQUIRED)
add_test(NAME "version scripts" COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_version_scripts.py)
set_tests_properties("version scripts" PROPERTIES TIMEOUT 120)
