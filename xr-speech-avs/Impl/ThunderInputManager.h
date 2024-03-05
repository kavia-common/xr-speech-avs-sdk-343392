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
//#include "../avs_sdt/avs_sdt.h"
#include "../AVS.h"
#include "VirtualKeyboard.h"
#include <VoiceToApps/VoiceToApps.h>
#include <VoiceToApps/VideoSkillInterface.h>
#include <VoiceToApps/VideoSkillJsonUtils.h>
#include <rdkx_logger.h>
#include <rapidjson/document.h>

#include <acsdk/Sample/InteractionManager/InteractionManager.h>
#include <AVSCommon/SDKInterfaces/ConnectionStatusObserverInterface.h>
#include <AVSCommon/SDKInterfaces/MessageObserverInterface.h>
#include <AVSCommon/SDKInterfaces/CapabilitiesObserverInterface.h>
#include <acsdk/Sample/TemplateRuntime/TemplateRuntimePresentationAdapterObserverInterface.h>
#include <acsdk/TemplateRuntimeInterfaces/TemplateRuntimeObserverInterface.h>
#include <acsdkAudioPlayerInterfaces/AudioPlayerObserverInterface.h>
#include <acsdkAlertsInterfaces/AlertObserverInterface.h>
#include <AVSCommon/SDKInterfaces/GUIActivityEvent.h>
#include <AVSCommon/SDKInterfaces/GUIActivityEventObserverInterface.h>
#include <AVSCommon/SDKInterfaces/FocusManagerInterface.h>
#include <AVSCommon/SDKInterfaces/SpeakerManagerInterface.h>
#if defined(ENABLE_SMART_SCREEN_SUPPORT)
#include <IPCServerSampleApp/SampleApplication.h>
#endif

#include <AVSCommon/SDKInterfaces/StateProviderInterface.h>

#include <atomic>

/// The namespace for this capability agent.
static const std::string NAMESPACE_APP_STATE_REPORTER{"Alexa.ApplicationStateReporter"};
/// Property name for Alexa.ApplicationStateReporter
static const std::string APP_STATE_REPORTER_PROPERTY{"ForegroundApplication"};

static const alexaClientSDK::avsCommon::avs::NamespaceAndName APPLICATION_STATE{NAMESPACE_APP_STATE_REPORTER, APP_STATE_REPORTER_PROPERTY};

/// Observes user input from the console and notifies the interaction manager of the user's intentions.
class ThunderInputManager
    : public alexaClientSDK::avsCommon::sdkInterfaces::AuthObserverInterface,
    public alexaClientSDK::avsCommon::sdkInterfaces::CapabilitiesDelegateObserverInterface,
    public alexaClientSDK::registrationManager::RegistrationObserverInterface,
    public alexaClientSDK::avsCommon::sdkInterfaces::DialogUXStateObserverInterface,
    public alexaClientSDK::sampleApplications::common::TemplateRuntimePresentationAdapterObserverInterface,
    public alexaClientSDK::templateRuntimeInterfaces::TemplateRuntimeObserverInterface,
    public alexaClientSDK::acsdkAudioPlayerInterfaces::AudioPlayerObserverInterface,
    public alexaClientSDK::avsCommon::sdkInterfaces::MessageObserverInterface,
    public alexaClientSDK::avsCommon::sdkInterfaces::ConnectionStatusObserverInterface,
    public alexaClientSDK::acsdkAlertsInterfaces::AlertObserverInterface,
    public alexaClientSDK::avsCommon::sdkInterfaces::GUIActivityEventObserverInterface,
    public alexaClientSDK::avsCommon::sdkInterfaces::StateProviderInterface,
    public alexaClientSDK::avsCommon::sdkInterfaces::ChannelObserverInterface,
    public alexaClientSDK::avsCommon::sdkInterfaces::SpeakerManagerObserverInterface
{
    public:
        static std::unique_ptr<ThunderInputManager> create(std::shared_ptr<alexaClientSDK::sampleApplications::common::InteractionManager> interactionManager);
#if defined(ENABLE_SMART_SCREEN_SUPPORT)
        static std::unique_ptr<ThunderInputManager> create(std::shared_ptr<alexaClientSDK::avsCommon::sdkInterfaces::ContextManagerInterface> ContextManager);
#endif
        avsvirtualkeyinput::virtualkeyinput keyInput;
        skillmapper::voiceToApps vta;
        int m_vtaFlag = 0;
        alexaClientSDK::avsCommon::avs::PlayerActivity m_playerState = alexaClientSDK::avsCommon::avs::PlayerActivity::IDLE;

        void onLogout() override;
        void onDialogUXStateChanged(DialogUXState newState) override;
        void receive(const std::string& contextId, const std::string& message) override;

        //audio Player
        void onPlayerActivityChanged (alexaClientSDK::avsCommon::avs::PlayerActivity state, const Context &context) override;
        bool isAudioPlaying(void);
        //template card
        void renderTemplateCard(const std::string& jsonPayload) override;
        void clearRenderTemplateCard() override;
        void renderPlayerInfoCard(const std::string &jsonPayload, TemplateRuntimeObserverInterface::AudioPlayerInfo info) override;
        void clearPlayerInfoCard() override;
        void provideState(const alexaClientSDK::avsCommon::avs::CapabilityTag& stateProviderName, unsigned int stateRequestToken) override;

        int handleVSKDirective(const rapidjson::Document &document);
        void NotifyDialogUXStateChanged(DialogUXState newState);
        
        bool isAlertActive();

        void shutdown(){
             XLOGD_DEBUG("ThunderInputManager shutdown");
             keyInput.~virtualkeyinput();
        }

    private:
        std::string playerStateToStr(alexaClientSDK::avsCommon::avs::PlayerActivity state);
        std::string dialogUxStateToStr(DialogUXState state);
        std::string authStateToStr(AuthObserverInterface::State state);
        void sendStateReport(std::string state_reporter, std::string state);
        std::string Get_CurrentActivityStates(void);
        
        ThunderInputManager(std::shared_ptr<alexaClientSDK::sampleApplications::common::InteractionManager> interactionManager);
#if defined(ENABLE_SMART_SCREEN_SUPPORT)
        ThunderInputManager(std::shared_ptr<alexaClientSDK::avsCommon::sdkInterfaces::ContextManagerInterface> ContextManager);
#endif
        void onConnectionStatusChanged(const alexaClientSDK::avsCommon::sdkInterfaces::ConnectionStatusObserverInterface::Status status, const alexaClientSDK::avsCommon::sdkInterfaces::ConnectionStatusObserverInterface::ChangedReason reason) override;
        void onAuthStateChange(AuthObserverInterface::State newState, AuthObserverInterface::Error newError) override;
        void onCapabilitiesStateChange (CapabilitiesDelegateObserverInterface::State newState, CapabilitiesDelegateObserverInterface::Error newError, const std::vector< std::string > &addedOrUpdatedEndpointIds, const std::vector< std::string > &deletedEndpointIds) override;
        void onAlertStateChange(const alexaClientSDK::acsdkAlertsInterfaces::AlertObserverInterface::AlertInfo& alertInfo) override;
        
        void onGUIActivityEventReceived(const std::string& source, const alexaClientSDK::avsCommon::sdkInterfaces::GUIActivityEvent& activityEvent) override;
        void onSpeakerSettingsChanged(const alexaClientSDK::avsCommon::sdkInterfaces::SpeakerManagerObserverInterface::Source& source,const alexaClientSDK::avsCommon::sdkInterfaces::ChannelVolumeInterface::Type& type,const alexaClientSDK::avsCommon::sdkInterfaces::SpeakerInterface::SpeakerSettings& settings) override;
        void onFocusChanged(alexaClientSDK::avsCommon::avs::FocusState state, alexaClientSDK::avsCommon::avs::MixingBehavior behavior) override {
        }

        std::shared_ptr<alexaClientSDK::sampleApplications::common::InteractionManager> m_interactionManager;
#if defined(ENABLE_SMART_SCREEN_SUPPORT)
        std::shared_ptr<alexaClientSDK::sampleApplications::ipcServerSampleApp::gui::GUIManager> m_guiManager;
#endif
        std::shared_ptr<alexaClientSDK::avsCommon::sdkInterfaces::ContextManagerInterface> m_ContextManager;
        
        std::atomic_bool m_limitedInteraction;
        
        std::string m_currentDialogUXState;
        std::string m_GUIActivityState;
        std::string m_GUIManagerActivityState;
        std::string m_GUIPlayerActivityState;
                
        bool AlertActive;
        bool ismute;
    public:
        std::string m_CurrentAppState;
};

