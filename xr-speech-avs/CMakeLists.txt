# If not stated otherwise in this file or this component's LICENSE file the
# following copyright and licenses apply:
#
# Copyright 2022 RDK Management
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
# http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
#
# Copyright 2020 Metrological
# Licensed under the Apache License, Version 2.0
#

project(AVS)

cmake_minimum_required(VERSION 3.3 FATAL_ERROR)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

find_package(WPEFramework REQUIRED)
find_package(${NAMESPACE}Definitions REQUIRED)
message(NOTICE "NAMESPACE is '${NAMESPACE}'")

find_package(GStreamer REQUIRED)
find_package(AlexaClientSDK REQUIRED)

find_package(Asio REQUIRED)
pkg_check_modules(PC_EVDEV libevdev REQUIRED)

find_path(EVDEV_INCLUDE_DIR libevdev/libevdev.h
          HINTS ${PC_EVDEV_INCLUDE_DIRS} ${PC_EVDEV_INCLUDEDIR})
find_library(EVDEV_LIBRARY
        NAMES evdev libevdev)

set(AVS_NAME "AVS" CACHE STRING "The component name")
set(AVS_PLATFORM "rpi3" CACHE STRING "Platform name (currently only rpi3)")
set(AVS_DATA_PATH "/usr/share/WPEFramework/" CACHE STRING "Path were AVS data will be stored")
set(AVS_ALEXA_CLIENT_MOD_CONFIG "${AVS_DATA_PATH}/${AVS_NAME}/AlexaClientSDKConfig.json" CACHE STRING "Path to modified AlexaClientSDKConfig")
set(AVS_ALEXA_CLIENT_CONFIG "${AVS_DATA_PATH}/${AVS_NAME}/AlexaClientSDKConfig.json" CACHE STRING "Path to AlexaClientSDKConfig")
set(AVS_SMART_SCREEN_CONFIG "${AVS_DATA_PATH}/${AVS_NAME}/SmartScreenSDKConfig.json" CACHE STRING "Path to SmartScreenSDKConfig")
set(AVS_LOG_LEVEL "DEBUG9" CACHE STRING "Default log level for the SDK")
set(AVS_ENABLE_SMART_SCREEN_SUPPORT ON CACHE BOOL "Compile in the Smart Screen support")
set(AVS_ENABLE_VIDEO_CONTROLLERS ON CACHE BOOL "Compile with video skill support")
set(AVS_SKILL_HANDLER_FROM_UI ON CACHE BOOL "Support to handle video sills from UI")
set(AVS_OVERLAY_HANDLER_FROM_UI OFF CACHE BOOL "Support to handle video sills from UI")
set(AVS_SYNC_VOL_CHANGE_WITH_ALERT OFF CACHE BOOL "Support to Alert volume sync")
set(AVS_SDT_WS_PORT "1234" CACHE STRING "Default port for SDT WS")
set(AVS_NP_SERVER_ADDR "localhost" CACHE STRING "Default Nopoll websocket server addr")
set(AVS_NP_LISTEN_ADDR "0.0.0.0" CACHE STRING "Default Nopoll listener addr")
set(AVS_ENABLE_KWD OFF CACHE BOOL "Support to farfield")

option(AVS_PKCS11_SOFTHSM "Enable AVS reference SoftHSM based PKCS11 support." OFF)

if(AVS_PKCS11_SOFTHSM)
    add_subdirectory("AVSReferenceSoftHSMImplementation")
endif()

# TODO: remove me ;)
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fdiagnostics-color=always")

set(BINARY_NAME xr-avs)
string(TOLOWER ${NAMESPACE} STORAGE_DIRECTORY)

if(GSTREAMER_FOUND)
    add_definitions(-DGSTREAMER_MEDIA_PLAYER)
endif()

add_definitions(-DRAPIDJSON_HAS_STDSTRING)

set(AVS_SMARTSCREEN_SOURCES)
list(APPEND AVS_SMARTSCREEN_SOURCES
        AVS.cpp
        nopoll_listener.cpp
	./Impl/ThunderInputManager.cpp
	./Impl/ThunderLogger.cpp
	./Impl/SmartScreen/SmartScreen.cpp
)

if(AVS_ENABLE_KWD)
    list(APPEND AVS_SMARTSCREEN_SOURCES
        ./Impl/MicHandler.cpp
        ./Impl/PryonKeywordDetector.cpp
    )
    add_definitions(-DKWD_PRYON)
endif()

#add_library(${LIBRARY_NAME} ${AVS_SMARTSCREEN_SOURCES})
add_executable(${BINARY_NAME} ${AVS_SMARTSCREEN_SOURCES})

set_target_properties(${BINARY_NAME} PROPERTIES
    CXX_STANDARD 11
    CXX_STANDARD_REQUIRED YES)

if(AVS_ENABLE_VIDEO_CONTROLLERS)
    add_definitions(-DENABLE_VIDEO_CONTROLLERS)
endif()

if(AVS_ENABLE_SMART_SCREEN_SUPPORT)
    add_definitions(-DENABLE_SMART_SCREEN_SUPPORT)
endif()

if(AVS_SKILL_HANDLER_FROM_UI)
    add_definitions(-DSKILL_HANDLER_FROM_UI)
endif()

if(AVS_OVERLAY_HANDLER_FROM_UI)
    add_definitions(-DOVERLAY_HANDLER_FROM_UI)
endif()

if(AVS_SYNC_VOL_CHANGE_WITH_ALERT)
    add_definitions(-DSYNC_VOL_CHANGE_WITH_ALERT)
endif()

if(AVS_ALEXA_CLIENT_MOD_CONFIG)
    add_definitions(-DALEXA_CLIENT_MOD_CONFIG="${AVS_ALEXA_CLIENT_MOD_CONFIG}")
endif()

if(AVS_ALEXA_CLIENT_CONFIG)
    add_definitions(-DALEXA_CLIENT_CONFIG="${AVS_ALEXA_CLIENT_CONFIG}")
endif()

if(AVS_SMART_SCREEN_CONFIG)
    add_definitions(-DSMART_SCREEN_CONFIG="${AVS_SMART_SCREEN_CONFIG}")
endif()

if(AVS_LOG_LEVEL)
    add_definitions(-DLOG_LEVEL="${AVS_LOG_LEVEL}")
endif()

if(AVS_SDT_WS_PORT)
    add_definitions(-DSDT_WS_PORT="${AVS_SDT_WS_PORT}")
endif()

if(AVS_NP_SERVER_ADDR)
    add_definitions(-DNP_SERVER_ADDR="${AVS_NP_SERVER_ADDR}")
endif()

if(AVS_NP_LISTEN_ADDR)
    add_definitions(-DNP_LISTEN_ADDR="${AVS_NP_LISTEN_ADDR}")
endif()

add_subdirectory("Integration")
add_subdirectory("avs_sdt")

target_include_directories(${BINARY_NAME} PUBLIC
     ${AVSDSDK_INCLUDE_DIRS}
     ${THUNDER_INCLUDE_DIRS}
     Impl/
     ${ALEXA_CLIENT_SDK_INCLUDES}
     ${ALEXA_SMART_SCREEN_SDK_INCLUDES}
     ${EVDEV_INCLUDE_DIR} ${LIBUDEV_INCLUDE_DIRECTORIES})

target_link_libraries(${BINARY_NAME}
    PRIVATE
        ${NAMESPACE}Definitions::${NAMESPACE}Definitions
        ${ALEXA_CLIENT_SDK_LIBRARIES}
        ${ALEXA_SMART_SCREEN_SDK_LIBRARIES}
        APLClient
        LibIPCServerSampleApp
        Communication
        ${EVDEV_LIBRARY})

if(GSTREAMER_FOUND)
    target_include_directories(${BINARY_NAME} PUBLIC ${GSTREAMER_INCLUDES})
    target_link_libraries(${BINARY_NAME}
        PRIVATE
            ${GSTREAMER_LIBRARIES}
            MediaPlayer)
    add_definitions(-DGSTREAMER_MEDIA_PLAYER)
endif()

if(ASIO_FOUND)
    target_include_directories(${BINARY_NAME} PRIVATE Asio::Asio)
    add_definitions(-DASIO_STANDALONE)
else()
    message(FATAL_ERROR "MISSING Asio (Standalone) Library")
endif()

install(TARGETS ${BINARY_NAME}
    DESTINATION bin/)

