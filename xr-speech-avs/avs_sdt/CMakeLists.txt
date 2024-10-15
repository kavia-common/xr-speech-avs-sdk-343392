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
#


set(LIBRARY_NAME xr-speech-avs)
string(TOLOWER ${NAMESPACE} STORAGE_DIRECTORY)


set(AVS_SDT_SOURCES)
list(APPEND AVS_SDT_SOURCES
	avs_sdt.c
    nopoll_client.c
)

add_library(${LIBRARY_NAME}
    SHARED
        ${AVS_SDT_SOURCES})

install(TARGETS ${LIBRARY_NAME}
    DESTINATION lib/)

