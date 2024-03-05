/*
 * If not stated otherwise in this file or this component's LICENSE file the
 * following copyright and licenses apply:
 *
 * Copyright 2022 RDK Management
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
 *
 * Copyright 2020 Metrological
 * Licensed under the Apache License, Version 2.0
 *
 */

#pragma once

#include <IPCServerSampleApp/SampleApplication.h>
#include "ThunderVoiceHandler.h"
#include "ThunderInputManager.h"

#if defined(KWD_PRYON)
 #include "PryonKeywordDetector.h"
#endif

#include <VoiceToApps/VoiceToApps.h>
#include <VoiceToApps/VideoSkillInterface.h>
#include <AVSCommon/SDKInterfaces/ContextManagerInterface.h>
#include <AVSCommon/AVS/NamespaceAndName.h>
#include <AVSCommon/AVS/StateRefreshPolicy.h>

#include <AVSCommon/SDKInterfaces/Endpoints/EndpointIdentifier.h>
#include <AVSCommon/AVS/CapabilityTag.h>
#include <AVSCommon/AVS/CapabilityState.h>
#include <AVSCommon/SDKInterfaces/AlexaStateChangeCauseType.h>

#include <vector>
#include <unistd.h>


class SmartScreen
: private alexaClientSDK::sampleApplications::ipcServerSampleApp::SampleApplication{
    public:
        SmartScreen()
            : v_writer(nullptr)
              , aspInputInteractionHandler(nullptr)
              , m_isStarted(false)
              , m_thunderInputManager(nullptr)
              , m_thunderVoiceHandler(nullptr)
              , speakerManagerInterface(nullptr)
              , m_audioFocusManager(nullptr)
        {
        }

        SmartScreen(const SmartScreen&) = delete;
        SmartScreen& operator=(const SmartScreen&) = delete;
        ~SmartScreen()
        {
        }

    public:
        void Initialize();
        bool Deinitialize();
        skillmapper::voiceToApps vta;
        std::thread AVSAppThread;
        bool CreataDataStream();
        bool InitThunderInputManager();
        std::string GetBearerToken();

    private:
        bool InitSDKLogs(const string& logLevel);

    public:
        void Start();
        void Stop();
        void Data(const uint32_t sequenceNo, const uint8_t data[], const uint16_t length);
        void ResetLogin();
        void ChangeVolume(int8_t volume,bool setMute,bool mute);
        void ChangeDeviceSettings(char* setting_type, void* value);
        void DismissActiveAlert();
        void ChangeReport(std::string Namespace,std::string EvtName,std::string EvtValue);

    private:
        std::shared_ptr<ThunderInputManager> m_thunderInputManager;
        std::shared_ptr<ThunderVoiceHandler<alexaClientSDK::sampleApplications::ipcServerSampleApp::gui::GUIManager>> m_thunderVoiceHandler;
        std::shared_ptr<alexaClientSDK::avsCommon::avs::AudioInputStream::Writer> v_writer;
        std::shared_ptr<InteractionHandler<alexaClientSDK::sampleApplications::ipcServerSampleApp::gui::GUIManager>> aspInputInteractionHandler;
        std::shared_ptr<alexaClientSDK::avsCommon::sdkInterfaces::SpeakerManagerInterface> speakerManagerInterface;
        std::shared_ptr<alexaClientSDK::avsCommon::sdkInterfaces::ContextManagerInterface> contextManagerInterface;
        /// The focus manager for audio channels.
        std::shared_ptr<alexaClientSDK::avsCommon::sdkInterfaces::FocusManagerInterface> m_audioFocusManager;
        bool m_isStarted;
};

