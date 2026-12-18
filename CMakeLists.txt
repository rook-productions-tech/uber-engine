cmake_minimum_required(VERSION 3.25.0)

# macOS: universal binary (Intel + Apple Silicon), macOS 11 or later.
# Set before project() so every target, including the SDK's, uses them.
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "macOS deployment target")
set(CMAKE_OSX_ARCHITECTURES "x86_64;arm64" CACHE STRING "macOS architectures")

# SDK options: build only what we need. VSTGUI stays on (Übersub's proven
# configuration; the product editors use it later). The hosting examples give
# us `validator` and `editorhost`.
set(SMTG_ENABLE_VST3_PLUGIN_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SMTG_ENABLE_VST3_HOSTING_EXAMPLES ON CACHE BOOL "" FORCE)
set(SMTG_ENABLE_VSTGUI_SUPPORT ON CACHE BOOL "" FORCE)
# We run the validator ourselves, after the final code signature (below).
set(SMTG_RUN_VST_VALIDATOR OFF CACHE BOOL "" FORCE)

set(vst3sdk_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/external/vst3sdk")
if(NOT EXISTS "${vst3sdk_SOURCE_DIR}/CMakeLists.txt")
    message(FATAL_ERROR "VST3 SDK missing: run `git submodule update --init --recursive`")
endif()

project(UberEngine
    VERSION 0.0.1.0
    DESCRIPTION "Über Engine: shared rhythm engine and the plug-ins built on it"
    LANGUAGES C CXX
)

# VSTGUI's and editorhost's macOS platform code is Objective-C++ (.mm). Our
# own code has none.
if(APPLE)
    enable_language(OBJC OBJCXX)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# The SDK reads the Xcode version from `xcodebuild`, which only exists with full
# Xcode. With Command Line Tools only, take the version from the CLT package
# (CLT 16.3 ships the same compiler as Xcode 16.3), so the SDK's checks and its
# ad-hoc code signing step behave as they would under Xcode.
if(APPLE AND NOT CMAKE_GENERATOR STREQUAL "Xcode" AND NOT DEFINED ENV{XCODE_VERSION})
    execute_process(COMMAND xcodebuild -version RESULT_VARIABLE _xcb_rc OUTPUT_QUIET ERROR_QUIET)
    if(NOT _xcb_rc EQUAL 0)
        execute_process(COMMAND pkgutil --pkg-info=com.apple.pkg.CLTools_Executables
                        OUTPUT_VARIABLE _clt_info ERROR_QUIET)
        string(REGEX MATCH "version: ([0-9]+\\.[0-9]+)" _clt_match "${_clt_info}")
        if(NOT CMAKE_MATCH_1)
            message(FATAL_ERROR "Neither Xcode nor the Command Line Tools were found")
        endif()
        set(ENV{XCODE_VERSION} "${CMAKE_MATCH_1}")
        set(XCODE_VERSION "${CMAKE_MATCH_1}")
        message(STATUS "UberEngine: no Xcode, using Command Line Tools ${XCODE_VERSION}")
    endif()
endif()

add_subdirectory(${vst3sdk_SOURCE_DIR} ${PROJECT_BINARY_DIR}/vst3sdk)
smtg_enable_vst3_sdk()

# VSTGUI's headers don't build under our warning flags (unused parameters,
# GNU variadic macros). Mark its include directories as system headers for
# the targets that use them, so the flags apply to our code only.
set_target_properties(vstgui vstgui_uidescription vstgui_support PROPERTIES SYSTEM TRUE)

enable_testing()

# Warnings for our own code only (the SDK keeps its own settings). Our targets
# build with standard floating point: the SDK's -ffast-math applies only inside
# its own directory, never here.
set(UBER_WARNINGS
    $<$<CXX_COMPILER_ID:AppleClang,Clang,GNU>:-Wall -Wextra -Wpedantic -Werror>
    $<$<CXX_COMPILER_ID:MSVC>:/W4 /WX>
)

# --- VST3 plug-in helper ------------------------------------------------------
# uber_add_vst3(<target> BUNDLE_ID <id> DISPLAY_NAME <UTF-8 name> SOURCES <file>...)
# Builds <target>.vst3, fills its Info.plist, ad-hoc signs it, runs the SDK
# validator on the signed bundle after each build, and registers the same
# validator run as the ctest `vst3-validator-<target>`.
function(uber_add_vst3 target)
    cmake_parse_arguments(PARSE_ARGV 1 ARG "" "BUNDLE_ID;DISPLAY_NAME" "SOURCES")
    if(NOT ARG_BUNDLE_ID OR NOT ARG_DISPLAY_NAME OR NOT ARG_SOURCES)
        message(FATAL_ERROR "uber_add_vst3(${target}): BUNDLE_ID, DISPLAY_NAME and SOURCES are required")
    endif()

    smtg_add_vst3plugin(${target} ${ARG_SOURCES})
    smtg_target_configure_version_file(${target})
    target_compile_features(${target} PUBLIC cxx_std_17)
    target_compile_options(${target} PRIVATE ${UBER_WARNINGS})
    target_link_libraries(${target} PRIVATE sdk)

    if(SMTG_MAC)
        smtg_target_set_bundle(${target}
            BUNDLE_IDENTIFIER "${ARG_BUNDLE_ID}"
            COMPANY_NAME "Reuben Durham"
        )
        # The SDK fills Info.plist only under the Xcode generator; do it here
        # for Ninja/Make builds. The display name goes in at configure time
        # (@ONLY); the ${MACOSX_BUNDLE_*} keys stay for CMake to fill.
        set(UBER_DISPLAY_NAME "${ARG_DISPLAY_NAME}")
        set(_plist "${PROJECT_BINARY_DIR}/plist/${target}.plist.in")
        configure_file("${PROJECT_SOURCE_DIR}/resource/Info.plist.in" "${_plist}" @ONLY)
        set_target_properties(${target} PROPERTIES
            MACOSX_BUNDLE_INFO_PLIST "${_plist}"
            MACOSX_BUNDLE_GUI_IDENTIFIER "${ARG_BUNDLE_ID}"
            MACOSX_BUNDLE_BUNDLE_NAME "${target}"
            MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
            MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}.${PROJECT_VERSION_PATCH}"
            MACOSX_BUNDLE_COPYRIGHT "© 2026 Reuben Durham"
        )
        # Seal the finished bundle (after the SDK adds moduleinfo.json), then
        # validate the bundle as shipped. Ad-hoc signature for local use; a
        # Developer ID signature and notarisation come before any release.
        get_target_property(_bundle ${target} SMTG_PLUGIN_PACKAGE_PATH)
        add_custom_command(TARGET ${target} POST_BUILD
            COMMAND codesign --force --sign - "${_bundle}"
            COMMAND codesign --verify --deep --strict "${_bundle}"
            COMMENT "${target}: ad-hoc signing the bundle"
        )
        smtg_target_run_vst_validator(${target})
        add_test(NAME vst3-validator-${target} COMMAND $<TARGET_FILE:validator> "${_bundle}")
    elseif(SMTG_WIN)
        # Windows resource file (version info) is added with the Windows build.
    endif()
endfunction()

# --- Scaffolding plug-ins (M0) ------------------------------------------------
# Temporary names (docs/PLAN.md names the products, not these). They are
# removed or replaced when the first real product target is built.
uber_add_vst3(UberEmptyInstrument
    BUNDLE_ID "com.reubendurham.uber-empty-instrument"
    DISPLAY_NAME "Über Empty Instrument"
    SOURCES
        products/empty_instrument/ids.h
        products/empty_instrument/version.h
        products/empty_instrument/processor.h
        products/empty_instrument/processor.cpp
        products/empty_instrument/controller.h
        products/empty_instrument/controller.cpp
        products/empty_instrument/factory.cpp
)

uber_add_vst3(UberEmptyEffect
    BUNDLE_ID "com.reubendurham.uber-empty-effect"
    DISPLAY_NAME "Über Empty Effect"
    SOURCES
        products/empty_effect/ids.h
        products/empty_effect/version.h
        products/empty_effect/processor.h
        products/empty_effect/processor.cpp
        products/empty_effect/controller.h
        products/empty_effect/controller.cpp
        products/empty_effect/factory.cpp
)

# --- Host probe (M0 tool) -----------------------------------------------------
# One bundle, two classes (Über Probe Instrument, Über Probe Effect). The pure
# model and the log file are a library of their own, so uber_probe_tests can
# test them without the SDK.
add_library(uber_probe_model STATIC
    tools/host_probe/probe_model.h
    tools/host_probe/probe_model.cpp
    tools/host_probe/probe_log.h
    tools/host_probe/probe_log.cpp
)
target_compile_features(uber_probe_model PUBLIC cxx_std_17)
target_compile_options(uber_probe_model PRIVATE ${UBER_WARNINGS})
set_target_properties(uber_probe_model PROPERTIES POSITION_INDEPENDENT_CODE ON)
uber_add_vst3(UberHostProbe
    BUNDLE_ID "com.reubendurham.uber-host-probe"
    DISPLAY_NAME "Über Host Probe"
    SOURCES
        tools/host_probe/ids.h
        tools/host_probe/version.h
        tools/host_probe/processor.h
        tools/host_probe/processor.cpp
        tools/host_probe/controller.h
        tools/host_probe/controller.cpp
        tools/host_probe/factory.cpp
)
target_link_libraries(UberHostProbe PRIVATE uber_probe_model)

# --- Tests --------------------------------------------------------------------
# Class IDs: every FUID in every ids.h is distinct, and none is Übersub's.
add_executable(uber_ids_tests
    tests/test.h
    tests/test_main.cpp
    tests/plugins/test_ids.cpp
)
target_include_directories(uber_ids_tests PRIVATE products tools)
target_link_libraries(uber_ids_tests PRIVATE pluginterfaces)
if(SMTG_MAC)
    # pluginterfaces' FUID::generate calls CoreFoundation.
    target_link_libraries(uber_ids_tests PRIVATE "-framework CoreFoundation")
endif()
target_compile_options(uber_ids_tests PRIVATE ${UBER_WARNINGS})
add_test(NAME ids-tests COMMAND uber_ids_tests)

# Host probe model: test pattern, block record and log line, log file.
add_executable(uber_probe_tests
    tests/test.h
    tests/test_main.cpp
    tests/tools/test_host_probe.cpp
)
target_include_directories(uber_probe_tests PRIVATE tools)
target_link_libraries(uber_probe_tests PRIVATE uber_probe_model)
target_compile_options(uber_probe_tests PRIVATE ${UBER_WARNINGS})
add_test(NAME probe-tests COMMAND uber_probe_tests)
