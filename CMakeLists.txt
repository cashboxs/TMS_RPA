# SPDX-License-Identifier: GPL-3.0-only
# Copyright (c) 2026 cashboxs (original project material only)
# TMS_RPA | See ADDITIONAL_TERMS.md and THIRD_PARTY_NOTICES.md.
cmake_minimum_required(VERSION 3.24)

if(NOT EXISTS "${CMAKE_CURRENT_LIST_DIR}/ports/commonlibsse-ng/portfile.cmake")
    message(FATAL_ERROR "Missing bundled NG 12.1.0 overlay port. Restore ports/commonlibsse-ng/ from the complete template.")
endif()

project(TMS_RPA VERSION 1.0.0 LANGUAGES CXX ASM_MASM)
add_library(RPAJoin OBJECT src/RPAJoinResult.asm src/RPASplitJoin.asm)
set(TMS_AUTHOR "cashboxs")
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreadedDLL)

find_package(CommonLibSSE CONFIG REQUIRED)
configure_file(src/RPAPluginInfo.h.in "${CMAKE_CURRENT_BINARY_DIR}/generated/RPAPluginInfo.h" @ONLY)

add_commonlibsse_plugin(${PROJECT_NAME}
    AUTHOR "${TMS_AUTHOR}"
    SOURCES
        src/RPAPlugin.cpp
        src/RPAActions.cpp
        src/RPAMenu.cpp
        src/RPAEntryGate.cpp
        src/RPADiagnostics.h
        src/RPAChain.h
        src/RPABoundary.h
        src/RPAArmPose.h
        src/RPATwoBone.h
        src/RPAHand.h
        src/RPAFingers.h
        src/RPARain.cpp
        src/RPARain.h
        src/RPAConfig.h
        src/RPAPCH.h
        src/RPAPluginInfo.h.in
)
target_sources(${PROJECT_NAME} PRIVATE $<TARGET_OBJECTS:RPAJoin>)
target_include_directories(${PROJECT_NAME} PRIVATE src "${CMAKE_CURRENT_BINARY_DIR}/generated")
target_compile_definitions(${PROJECT_NAME} PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)
target_compile_options(${PROJECT_NAME} PRIVATE
    "$<$<COMPILE_LANG_AND_ID:CXX,MSVC>:/W4;/permissive-;/Zc:preprocessor;/utf-8>"
    "$<$<COMPILE_LANG_AND_ID:CXX,MSVC>:/FI${CMAKE_CURRENT_SOURCE_DIR}/src/RPAPCH.h>"
)
