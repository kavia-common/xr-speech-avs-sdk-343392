/*
 * If not stated otherwise in this file or this component's LICENSE file the
 * following copyright and licenses apply:
 *
 * Copyright 2020 RDK Management
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 * http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#pragma once

#include <cstdlib>
#include <cstdint>
#include <sys/types.h>

#if defined(ENABLE_SMART_SCREEN_SUPPORT)
#include "SmartScreen/SmartScreen.h"
#endif

#include <AVSCommon/AVS/AudioInputStream.h>

#include <tinyalsa/asoundlib.h>

#include <pryon_lite_PRL2000.h>

bool microphone_init(void);
bool microphone_read(void);
void write_data( const uint8_t data[], const uint16_t length);
void microphone_set_writter(std::shared_ptr<alexaClientSDK::avsCommon::avs::AudioInputStream::Writer> writer);
void microphone_set_guimanager(std::shared_ptr<alexaClientSDK::sampleApplications::ipcServerSampleApp::gui::GUIManager> guiManager);
bool microphone_deinit(void);
void microphone_set_kwd_params(PryonLiteV2Handle *handle);
void write_kwd_engine( const uint8_t data[], const uint16_t length);
void microphone_initiate_tap(void);