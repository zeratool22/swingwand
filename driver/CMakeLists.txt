cmake_minimum_required(VERSION 3.20)
project(swingwand_driver CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
add_compile_options(/W4 /permissive- /utf-8)
add_compile_definitions(NOMINMAX WIN32_LEAN_AND_MEAN)

add_library(driver_swingwand SHARED src/driver_main.cpp src/devices.cpp src/phone_link.cpp)
target_include_directories(driver_swingwand SYSTEM PRIVATE third_party/openvr)
target_link_libraries(driver_swingwand PRIVATE ws2_32 iphlpapi)

# The folder SteamVR loads: dist/swingwand.
set(DIST ${CMAKE_SOURCE_DIR}/../dist/swingwand)
add_custom_command(TARGET driver_swingwand POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/resources ${DIST}/resources
    COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_SOURCE_DIR}/driver.vrdrivermanifest ${DIST}/
    COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:driver_swingwand> ${DIST}/bin/win64/driver_swingwand.dll)

enable_testing()
add_executable(unit_tests tests/unit_tests.cpp src/phone_link.cpp)
target_include_directories(unit_tests PRIVATE src)
target_link_libraries(unit_tests PRIVATE ws2_32 iphlpapi)
add_test(NAME unit_tests COMMAND unit_tests)
