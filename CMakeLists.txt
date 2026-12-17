cmake_minimum_required(VERSION 3.21)
project(OpenA2DP VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_C_STANDARD 99)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(OA2DP_MVP_RATE 48000 CACHE STRING "Fixed prototype sample rate (48000 or 44100)")
if(NOT OA2DP_MVP_RATE STREQUAL "48000" AND NOT OA2DP_MVP_RATE STREQUAL "44100")
    message(FATAL_ERROR "Unsupported OA2DP_MVP_RATE")
endif()
add_compile_definitions(OA2DP_MVP_RATE=${OA2DP_MVP_RATE})

option(OA2DP_BUILD_TESTS "Build unit tests" ON)
option(OA2DP_BUILD_DRIVERS "Build kernel drivers (needs the WDK and FindWDK)" OFF)
option(OA2DP_BUILD_USERMODE "Build service, codec adapters and management tools" ON)

set(OA2DP_THIRD_PARTY ${CMAKE_CURRENT_SOURCE_DIR}/third_party)

# --- portable protocol core ------------------------------------------------
add_library(oa2dp_core STATIC
    core/src/a2dp_codecs.c
    core/src/avdtp.c
    core/src/media.c
    core/src/pcm_ring.c
    core/src/settings.c)
target_include_directories(oa2dp_core PUBLIC core/include)
if(MSVC)
    target_compile_options(oa2dp_core PRIVATE /W4)
else()
    target_compile_options(oa2dp_core PRIVATE -Wall -Wextra -Wpedantic -Wshadow)
endif()

if(OA2DP_BUILD_TESTS)
    enable_testing()
    add_executable(oa2dp_tests
        core/tests/test_main.c core/tests/test_avdtp.c core/tests/test_codecs.c
        core/tests/test_media.c core/tests/test_ring.c core/tests/test_settings.c)
    target_link_libraries(oa2dp_tests PRIVATE oa2dp_core)
    add_test(NAME core COMMAND oa2dp_tests)
    add_executable(oa2dp_lifecycle_tests tests/build-candidate/lifecycle.c)
    target_include_directories(oa2dp_lifecycle_tests PRIVATE driver/oa2dp)
    add_test(NAME lifecycle COMMAND oa2dp_lifecycle_tests)
    add_executable(oa2dp_reconnect_tests tests/build-candidate/reconnect_probe.c)
    target_link_libraries(oa2dp_reconnect_tests PRIVATE oa2dp_core)
    add_test(NAME reconnect COMMAND oa2dp_reconnect_tests)
    add_executable(oa2dp_reconnect_intent_tests tests/reconnect_intent.cpp)
    target_include_directories(oa2dp_reconnect_intent_tests PRIVATE service/src)
    add_test(NAME reconnect_intent COMMAND oa2dp_reconnect_intent_tests)
    add_executable(oa2dp_acl_disconnect_monitor_tests tests/acl_disconnect_monitor.cpp)
    target_include_directories(oa2dp_acl_disconnect_monitor_tests PRIVATE service/src)
    add_test(NAME acl_disconnect_monitor COMMAND oa2dp_acl_disconnect_monitor_tests)
    find_package(Python3 COMPONENTS Interpreter QUIET)
    if(Python3_Interpreter_FOUND)
        add_test(NAME session_disconnect_contract
            COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_session_disconnect_contract.py)
    endif()
    add_executable(oa2dp_playback_retry_tests tests/playback_retry.cpp)
    target_include_directories(oa2dp_playback_retry_tests PRIVATE service/src)
    add_test(NAME playback_retry COMMAND oa2dp_playback_retry_tests)
endif()

if(NOT WIN32)
    return()  # everything below is Windows-only
endif()

if(OA2DP_BUILD_USERMODE)
# --- codec adapters ---------------------------------------------------------
add_library(oa2dp_codecs STATIC codecs/src/encoder.c codecs/src/enc_sbc.c)
target_include_directories(oa2dp_codecs PUBLIC codecs/include)
target_link_libraries(oa2dp_codecs PUBLIC oa2dp_core)
if(NOT EXISTS ${OA2DP_THIRD_PARTY}/sbc/sbc/sbc.c)
    message(FATAL_ERROR "Fixed SBC MVP requires an independently pinned, LGPL-compatible libsbc source tree")
endif()

# SBC + FastStream: libsbc (LGPL-2.1+), built as a DLL to keep it replaceable.
if(EXISTS ${OA2DP_THIRD_PARTY}/sbc/sbc/sbc.c)
    # Upstream SBC expects Autotools to generate and include config.h. Supply
    # the Windows build's minimal config and map the GCC-only attributes that
    # SBC uses for packed byte-only A2DP structures and visibility/inline hints.
    file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/sbc-config/config.h
        "#include <stdint.h>\n#if defined(_MSC_VER)\n#define __attribute__(x)\n#endif\n")
    add_library(sbc SHARED ${OA2DP_THIRD_PARTY}/sbc/sbc/sbc.c
        ${OA2DP_THIRD_PARTY}/sbc/sbc/sbc_primitives.c)
    target_compile_definitions(sbc PRIVATE HAVE_CONFIG_H)
    target_include_directories(sbc PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/sbc-config
        PUBLIC ${OA2DP_THIRD_PARTY}/sbc)
    set_target_properties(sbc PROPERTIES WINDOWS_EXPORT_ALL_SYMBOLS ON)
    if(MSVC)  # libsbc's public header uses POSIX ssize_t
        target_compile_definitions(sbc PUBLIC ssize_t=intptr_t)
    endif()
    target_compile_definitions(oa2dp_codecs PUBLIC OA2DP_WITH_LIBSBC)
    target_link_libraries(oa2dp_codecs PUBLIC sbc)
endif()

if(OA2DP_BUILD_TESTS)
    add_executable(test_encoders codecs/tests/test_encoders.c)
    target_link_libraries(test_encoders PRIVATE oa2dp_codecs)
    add_test(NAME encoders COMMAND test_encoders)
endif()

# --- service ----------------------------------------------------------------
add_executable(oa2dpsvc
    service/src/main.cpp service/src/session.cpp service/src/driver_io.cpp
    service/src/settings_store.cpp service/src/log.cpp)
target_include_directories(oa2dpsvc PRIVATE driver/common)
target_compile_definitions(oa2dpsvc PRIVATE UNICODE _UNICODE)
target_link_libraries(oa2dpsvc PRIVATE oa2dp_codecs cfgmgr32 bthprops shell32 advapi32)

# --- tools: shared device/settings logic, command line, graphical manager ------
add_library(oa2dp_manage STATIC tools/common/manage.cpp)
target_include_directories(oa2dp_manage PUBLIC tools/common)
target_compile_definitions(oa2dp_manage PUBLIC UNICODE _UNICODE)
target_link_libraries(oa2dp_manage PUBLIC oa2dp_core setupapi bthprops advapi32)

add_executable(oa2dpctl tools/oa2dpctl/oa2dpctl.cpp)
target_link_libraries(oa2dpctl PRIVATE oa2dp_manage)

add_executable(oa2dpgui WIN32 tools/oa2dpgui/oa2dpgui.cpp tools/oa2dpgui/oa2dpgui.rc)
target_link_libraries(oa2dpgui PRIVATE oa2dp_manage comctl32 shell32 user32 gdi32)
if(MSVC)
    # The .rc already embeds tools/oa2dpgui/oa2dpgui.manifest.
    target_link_options(oa2dpgui PRIVATE /MANIFEST:NO)
elseif(MINGW)
    target_link_options(oa2dpgui PRIVATE -municode)
endif()

endif() # OA2DP_BUILD_USERMODE

# --- drivers ------------------------------------------------------------------
if(OA2DP_BUILD_DRIVERS)
    list(APPEND CMAKE_MODULE_PATH ${OA2DP_THIRD_PARTY}/FindWDK/cmake)
    find_package(WDK REQUIRED)
    wdk_add_driver(oa2dp KMDF 1.15 WINVER 0x0A00 driver/oa2dp/driver.c driver/oa2dp/l2cap.c)
    # LLVM's default x64 executable base (0x140000000) is not a safe kernel image preference.
    target_link_options(oa2dp PRIVATE /BASE:0x1C1000000)

    # Virtual render endpoint: PortCls/WaveRT, derived from SYSVAD (MS-PL).
    # NTDDI 10.0.19041 for ExAllocatePool2; matches the INF decoration.
    wdk_add_driver(oa2dpaudio WINVER 0x0A00 NTDDI_VERSION 0x0A000008
        driver/oa2dpaudio/adapter.cpp
        driver/oa2dpaudio/control.cpp
        driver/oa2dpaudio/minwavert.cpp
        driver/oa2dpaudio/minwavertstream.cpp
        driver/oa2dpaudio/mintopo.cpp
        driver/oa2dpaudio/newdelete.cpp
        driver/oa2dpaudio/ring.c
        core/src/pcm_ring.c)
    target_include_directories(oa2dpaudio PRIVATE core/include driver/common)
    # _NEW_DELETE_OPERATORS_: we supply new/delete (newdelete.cpp), so the
    # WDK's stdunk.h must not define its own (as in SYSVAD).
    target_compile_definitions(oa2dpaudio PRIVATE PC_IMPLEMENTATION UNICODE _UNICODE
        _NEW_DELETE_OPERATORS_)
    target_link_libraries(oa2dpaudio WDK::PORTCLS WDK::STDUNK WDK::LIBCNTPR)
    target_link_options(oa2dpaudio PRIVATE /BASE:0x1C2000000)
endif()
