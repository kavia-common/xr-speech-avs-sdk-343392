#
# If not stated otherwise in this file or this component's LICENSE file the
# following copyright and licenses apply:
#
# Copyright 2023 RDK Management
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

cmake_minimum_required(VERSION 3.0)
set(PROJECT_NAME "avsSoftHSMKeyCreator")
set(DESCRIPTION "PKCS11 Encryption Reference Implementation for AVS using SoftHSM.")
set(DEFAULT_BUILD_TYPE "Release")

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

project(${PROJECT_NAME} VERSION 1.0.0 LANGUAGES CXX)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    message(STATUS "Setting build type to '${DEFAULT_BUILD_TYPE}' as none was specified.")
    set(CMAKE_BUILD_TYPE "${DEFAULT_BUILD_TYPE}" CACHE STRING "Choose the type of build." FORCE)
    set_property(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS "Debug" "Release" "MinSizeRel" "RelWithDebInfo")
endif()

find_package(RapidJSON REQUIRED)
find_package(RFC)
find_package(IARMBus)

include(CheckLibraryExists)
check_library_exists(dl dlopen "" HAVE_DLOPEN)

set(AVS_ALEXA_CLIENT_MOD_CONFIG "/opt/secure/AVS/AlexaClientSDKConfig.json" CACHE STRING "Modified AlexaClientConfig.json file name.")
set(AVS_ALEXA_CLIENT_CONFIG "${AVS_DATA_PATH}/${AVS_NAME}/AlexaClientSDKConfig.json" CACHE STRING "Absolute AlexaClientConfig.json file name.")
set(ACSDK_SOFTHSM_WORKDIR "/opt/secure/AVS/" CACHE STRING "ACSDK SoftHSM Configuration & token directory.")

include(GNUInstallDirs)

add_executable(${PROJECT_NAME} avsSoftHSMKeyCreator.cpp)
set_target_properties(${PROJECT_NAME} PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED YES
    CXX_EXTENSIONS NO
)

if(HAVE_DLOPEN)
    target_link_libraries(${PROJECT_NAME} PRIVATE ${CMAKE_DL_LIBS})
else()
    message(FATAL_ERROR "dl for dlopen not found.")
endif()

if(RapidJSON_FOUND)
    target_include_directories(${PROJECT_NAME} PRIVATE ${RapidJSON_INCLUDE_DIRS})
    target_link_libraries(${PROJECT_NAME} PRIVATE ${RapidJSON_LIB_DIRS})
else()
    message(FATAL_ERROR "RapidJSON not found.")
endif()

if(RFC_FOUND)
    message("RFC found; defining ACSDK_USE_RFC & RDK_BUILD")
    target_compile_definitions(${PROJECT_NAME} PRIVATE ACSDK_USE_RFC RDK_BUILD)
    target_include_directories(${PROJECT_NAME} PRIVATE ${RFC_INCLUDE_DIRS})
    target_link_libraries(${PROJECT_NAME} PRIVATE ${RFC_LIBRARIES})
else()
    message("RFC not found.")
endif()

if(IARMBUS_FOUND)
    message("IARMBus found; defining ACSDK_USE_IARMBUS")
    target_compile_definitions(${PROJECT_NAME} PRIVATE ACSDK_USE_IARMBUS)
    target_include_directories(${PROJECT_NAME} PRIVATE ${IARMBUS_INCLUDE_DIRS})
    target_link_libraries(${PROJECT_NAME} PRIVATE ${IARMBUS_LIBRARIES})
else()
    message("IARMBus not found.")
endif()

target_compile_definitions(${PROJECT_NAME} PRIVATE ALEXA_CLIENT_MOD_CONFIG="${AVS_ALEXA_CLIENT_MOD_CONFIG}")
target_compile_definitions(${PROJECT_NAME} PRIVATE ALEXA_CLIENT_CONFIG="${AVS_ALEXA_CLIENT_CONFIG}")
target_compile_definitions(${PROJECT_NAME} PRIVATE ACSDK_SOFTHSM_WORKDIR="${ACSDK_SOFTHSM_WORKDIR}")

# Install products
install(TARGETS ${PROJECT_NAME} RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
