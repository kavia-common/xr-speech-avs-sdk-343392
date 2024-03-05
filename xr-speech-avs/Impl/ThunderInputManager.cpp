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
 * Credit to Amazon SDK. Some code herein is obtained and modified from alexa/avs-device-sdk
 * which is under Copyright 2016-2019 Amazon.com, Inc. or its affiliates. All Rights Reserved.
 * Licensed under the Apache License, Version 2.0"
 *
 * Copyright 2020 Metrological
 * Licensed under the Apache License, Version 2.0
 *
 */

#include "ThunderInputManager.h"


using namespace alexaClientSDK::avsCommon::sdkInterfaces;

#if defined(ENABLE_SMART_SCREEN_SUPPORT)
    std::unique_ptr<ThunderInputManager>
ThunderInputManager::create(std::shared_ptr<alexaClientSDK::avsCommon::sdkInterfaces::ContextManagerInterface> ContextManager)
{
    if (!ContextManager) {
        XLOGD_ERROR("Invalid ContextManager passed to ThunderInputManager");
        return nullptr;
    }
    return std::unique_ptr<ThunderInputManager>(new ThunderInputManager(ContextManager));
}

ThunderInputManager::ThunderInputManager(std::shared_ptr<alexaClientSDK::avsCommon::sdkInterfaces::ContextManagerInterface>
        ContextManager)
: m_limitedInteraction{ false }
, m_playerState{alexaClientSDK::avsCommon::avs::PlayerActivity::IDLE}
, m_interactionManager{ nullptr }
, m_guiManager{ nullptr }
, m_ContextManager{ContextManager}
, AlertActive{ false }
, ismute{ false }
, m_currentDialogUXState{"unknown"}
, m_GUIActivityState{"UNKNOWN"}
, m_GUIManagerActivityState{"UNKNOWN"}
, m_GUIPlayerActivityState{"UNKNOWN"}
, m_CurrentAppState{"{\"foregroundApplication\": {\"id\":\"\",\"version\":\"\",\"type\":\"vsk\",\"metadata\":{\"categories\":[\"OTHER\"],\"isVisible\":false}}}"}
{
    XLOGD_DEBUG("Parsing VoiceToApps LEDs...");
    m_vtaFlag = vta.ioParse();
    set_vsk_msg_handler(&avs_server_msg);
}
#endif

std::unique_ptr<ThunderInputManager> ThunderInputManager::create(std::shared_ptr<alexaClientSDK::sampleApplications::common::InteractionManager> interactionManager)
{
    if (!interactionManager) {
        XLOGD_ERROR("Invalid InteractionManager passed to ThunderInputManager");
        return nullptr;
    }
    return std::unique_ptr<ThunderInputManager>(new ThunderInputManager(interactionManager));
}

ThunderInputManager::ThunderInputManager(std::shared_ptr<alexaClientSDK::sampleApplications::common::InteractionManager> interactionManager)
    : m_limitedInteraction{ false }
    , m_interactionManager{ interactionManager }
    , m_playerState{alexaClientSDK::avsCommon::avs::PlayerActivity::IDLE}
{
    XLOGD_DEBUG("Parsing VoiceToApps LEDs...");
    m_vtaFlag = vta.ioParse();
}

// to check if audioPlayer is in playing/buffering/paused state
bool ThunderInputManager::isAudioPlaying(void)
{
    using namespace alexaClientSDK::avsCommon::avs;
    bool state=(m_playerState == PlayerActivity::PLAYING) ||
        (m_playerState == PlayerActivity::BUFFER_UNDERRUN) ||
        (m_playerState == PlayerActivity::PAUSED);
    std::cout << __func__ << "Current Aud State =" << state <<std::endl;
    return state;
}

void ThunderInputManager::onPlayerActivityChanged (alexaClientSDK::avsCommon::avs::PlayerActivity state, const Context &context)
{
    m_playerState = state;
    std::cout << " onPlayerActivityChanged:  State change called ";
    using namespace skillmapper;
    using namespace alexaClientSDK::avsCommon::avs;
    AudioPlayerState smState = AudioPlayerState::UNKNOWN;
    switch (state) {
        case PlayerActivity::IDLE:
            std::cout << "idle ";
            smState = AudioPlayerState::IDLE;
            break;
        case PlayerActivity::PLAYING:
            std::cout << "playing ";
            smState = AudioPlayerState::PLAYING;
            break;
        case PlayerActivity::STOPPED:
            std::cout << "stopped" ;
            smState = AudioPlayerState::STOPPED;
            break;
        case PlayerActivity::PAUSED:
            std::cout << "paused ";
            smState = AudioPlayerState::PAUSED;
            break;
        case PlayerActivity::BUFFER_UNDERRUN:
            std::cout << "bufferring ";
            smState = AudioPlayerState::BUFFER_UNDERRUN;
            break;
        case PlayerActivity::FINISHED:
            std::cout << "finished ";
            smState = AudioPlayerState::FINISHED;
            break;
        default:
            std::cout << "unknown ";
            smState = AudioPlayerState::UNKNOWN;
    }

    std::cout << std::endl;
#ifndef OVERLAY_HANDLER_FROM_UI
    vta.handleAudioPlayerStateChangeNotification(smState);
#endif
    //sendStateReport("player",playerStateToStr(state));
    std::string param = Get_CurrentActivityStates();
    
    sendStateReport("dialog",param);
}

void ThunderInputManager::onDialogUXStateChanged(DialogUXState newState)
{
    m_currentDialogUXState = dialogUxStateToStr(newState);
    std::string param = Get_CurrentActivityStates();
    
    sendStateReport("dialog",param);
    XLOGD_DEBUG( "On dialog ux change %s",param.c_str());
#ifndef OVERLAY_HANDLER_FROM_UI
    NotifyDialogUXStateChanged(newState);
#endif

}

void ThunderInputManager::onGUIActivityEventReceived(const std::string& source, const alexaClientSDK::avsCommon::sdkInterfaces::GUIActivityEvent& activityEvent)
{
    static GUIActivityEvent APL_current_activityEvent = GUIActivityEvent::UNKNOWN;
    static GUIActivityEvent GuiManager_current_activityEvent = GUIActivityEvent::UNKNOWN;
    static GUIActivityEvent GuiPlayer_current_activityEvent = GUIActivityEvent::UNKNOWN;

    if((source.compare("APLCommandExecution") == 0) && (APL_current_activityEvent != activityEvent)){
        XLOGD_DEBUG( "GUI APL Change Event Recieved.");
        APL_current_activityEvent = activityEvent;
        m_GUIActivityState = alexaClientSDK::avsCommon::sdkInterfaces::guiActivityEventToString(activityEvent);
        std::string param = Get_CurrentActivityStates();

        sendStateReport("dialog",param);       
    }
    
    else if((source.compare("GUIManager") == 0) && (GuiManager_current_activityEvent != activityEvent)){
        XLOGD_DEBUG( "GUI APL Change Event Recieved.");
        GuiManager_current_activityEvent = activityEvent;
        m_GUIManagerActivityState = alexaClientSDK::avsCommon::sdkInterfaces::guiActivityEventToString(activityEvent);
        std::string param = Get_CurrentActivityStates();

        sendStateReport("dialog",param);       
    }
    else if((source.compare("RenderPlayerInfo") == 0) && (GuiPlayer_current_activityEvent != activityEvent)){
        XLOGD_DEBUG( "GUI Player Event Recieved.");
        GuiPlayer_current_activityEvent = activityEvent;
        m_GUIPlayerActivityState = alexaClientSDK::avsCommon::sdkInterfaces::guiActivityEventToString(activityEvent);
        std::string param = Get_CurrentActivityStates();
        
        sendStateReport("dialog",param);       
    }
}

void ThunderInputManager::onConnectionStatusChanged(const alexaClientSDK::avsCommon::sdkInterfaces::ConnectionStatusObserverInterface::Status status, const alexaClientSDK::avsCommon::sdkInterfaces::ConnectionStatusObserverInterface::ChangedReason reason)
{

     std::string alexaState;
    if (status == alexaClientSDK::avsCommon::sdkInterfaces::ConnectionStatusObserverInterface::Status::DISCONNECTED) {
        alexaState = "\"DISCONNECTED\"";
    } else if (status == alexaClientSDK::avsCommon::sdkInterfaces::ConnectionStatusObserverInterface::Status::PENDING) {
        alexaState = "\"CONNECTING\"";
    } else if (status == alexaClientSDK::avsCommon::sdkInterfaces::ConnectionStatusObserverInterface::Status::CONNECTED) {
        alexaState = "\"CONNECTED\"";
    }
    sendStateReport("alexa",alexaState);
    XLOGD_DEBUG("onConnectionStatusChanged: %s ...\n", alexaState.c_str());
}
void ThunderInputManager::renderTemplateCard(const std::string& jsonPayload)
{

    XLOGD_DEBUG("VoiceToApps template card: %s ...\n", jsonPayload.c_str());
    
#ifndef OVERLAY_HANDLER_FROM_UI   
    if (!m_vtaFlag) {
        XLOGD_DEBUG("VoiceToApps vtaFlag not initialized...");
        return;
    }    
    vta.curlCmdSendOnRcvMsg(jsonPayload);
#endif
}

void  ThunderInputManager::renderPlayerInfoCard (const std::string &jsonPayload,
        TemplateRuntimeObserverInterface::AudioPlayerInfo info)
{

}

void ThunderInputManager::onSpeakerSettingsChanged(const alexaClientSDK::avsCommon::sdkInterfaces::SpeakerManagerObserverInterface::Source& source,const alexaClientSDK::avsCommon::sdkInterfaces::ChannelVolumeInterface::Type& type,const alexaClientSDK::avsCommon::sdkInterfaces::SpeakerInterface::SpeakerSettings& settings)
{
    XLOGD_DEBUG("Speaker settings are changed: \n");
    ismute = settings.mute;
        
}

void ThunderInputManager::clearRenderTemplateCard()
{

}

void ThunderInputManager::clearPlayerInfoCard()
{

}

void ThunderInputManager::receive(const std::string& contextId, const std::string& message)
{
    XLOGD_DEBUG( "Message received from observer..%s",message.c_str());

    avs_server_msg(message.c_str(), (unsigned long)message.length());

    if (!m_vtaFlag) {
        XLOGD_ERROR("VoiceToApps vtaFlag not initialized...");
        return;
    }
    
    rapidjson::Document doc;
    if(parseJSONString(message, &doc)==true) {
        handleVSKDirective(doc);
    }

    std::string key = "\"namespace\":\"Alexa.ApiGateway\",\"name\":\"SetGateway\"";
    if (std::string::npos != message.find(key, 0)) {
        set_avs_gateway(message.c_str());
    }

#ifndef SKILL_HANDLER_FROM_UI
    key = "\"namespace\":\"SpeechSynthesizer\",\"name\":\"Speak\"";
    if (std::string::npos != message.find(key, 0)) {
            vta.curlCmdSendOnRcvMsg(message);
    }
    key = "\"namespace\":\"Alexa.Launcher\",\"name\":\"LaunchTarget\"";
    if (std::string::npos != message.find(key,0)) {
            processJsonBuffer(message);
    }
    key = "\"namespace\":\"Alexa.PlaybackController\"";
    if (std::string::npos != message.find(key,0)) {
            processJsonBuffer(message);
    }
#endif //SKILL_HANDLER_FROM_UI

}

//Parses the input directive, retrieves header, namespace & payload values and handles the conditions
int ThunderInputManager::handleVSKDirective(const rapidjson::Document &document)
{
    // Get 'directive'.
    rapidjson::Value::ConstMemberIterator VSK_dIt;
    if (!findJSONNode(document, "directive", &VSK_dIt)) {
        XLOGD_ERROR( "parseVSKHeader ERR: reason=directiveTagMissing");
        return -1;
    }
    // Get 'header'
    rapidjson::Value::ConstMemberIterator VSK_hdrIt;
    if (!findJSONNode(VSK_dIt->value, "header", &VSK_hdrIt)) {
        XLOGD_ERROR( "parseVSKHeader ERR: reason=headerTagMissing");
        return -1;
    }
    // Extract 'namespace'
    std::string hdrNameSpace;
    if (!retrieveValue(VSK_hdrIt->value, "namespace", &hdrNameSpace)) {
        XLOGD_ERROR( "parseVSKHeader ERR: reason=namespaceTagMissing");
        return -1;
    }
    // Extract 'doc[header][name]'
    std::string hdrName;
    if (!retrieveValue(VSK_hdrIt->value, "name", &hdrName)) {
        XLOGD_ERROR( "parseVSKHeader ERR: reason=nameTagMissing");
        return -1;
    }
    // Extract 'payload'
    std::string payload;
    if (!retrieveValue(VSK_dIt->value, "payload", &payload)) {
        XLOGD_ERROR( " ERR: reason=payloadTagMissing");
    }

    if((hdrNameSpace.compare("Alexa.KeypadController")) == 0)
    {
        rapidjson::Document payloadDoc;
        if (!parseJSONString(payload, &payloadDoc)) {
            return -1;
        }
        if(hdrName.compare("SendKeystroke") == 0) {
            std::string keyStroke;
            if(!retrieveValue(payloadDoc, "keystroke", &keyStroke)){
                return -1;
            }
            XLOGD_DEBUG( "Handle VSKDirective keystroke %s",keyStroke.c_str());
            if(!keyInput.keyPressRelease(keyStroke))
            {
                XLOGD_DEBUG( "keyPressRelease returned error.");
            }
        }
    }
    
    if((hdrNameSpace.compare("Alexa.PlaybackController")) == 0)
    {
        
        XLOGD_DEBUG( "Handle VSKDirective keystroke %s",hdrName.c_str());
        if(!keyInput.keyPressRelease(hdrName))
        {
            XLOGD_DEBUG( "keyPressRelease returned error.");
        }
            
    }
    
    return 0;
}

void ThunderInputManager::NotifyDialogUXStateChanged(DialogUXState newState)
{
    using namespace skillmapper;
    bool smartScreenEnabled = 0;
    static DialogUXState prevState = DialogUXState::IDLE;
    

#if defined(ENABLE_SMART_SCREEN_SUPPORT)
    smartScreenEnabled = 1;
#endif
    if (!m_vtaFlag) {
        XLOGD_ERROR("VoiceToApps vtaFlag not initialized during state change...");
    }

    switch (newState) {
        case DialogUXState::IDLE:
            vta.handleSDKStateChangeNotification(VoiceSDKState::VTA_IDLE, smartScreenEnabled, isAudioPlaying());
            std::cout << "Calling Smart screen notification with idle status " << std::endl;
            if(prevState != DialogUXState::IDLE)
            {
                XLOGD_DEBUG("AVS Voice session ended...!!!");
                std::string msg_payload = "{\"VoiceSession_Status\":\"SessionEnded\"}";
                avs_server_msg(msg_payload.c_str(), (unsigned long)msg_payload.length());
            }
            break;
        case DialogUXState::LISTENING:
            vta.handleSDKStateChangeNotification(VoiceSDKState::VTA_LISTENING, smartScreenEnabled, isAudioPlaying());
            break;
        case DialogUXState::EXPECTING:
            vta.handleSDKStateChangeNotification(VoiceSDKState::VTA_EXPECTING, smartScreenEnabled, isAudioPlaying());
#ifdef FILEAUDIO
            if (vta.invocationMode) {
                vta.fromExpecting = true;
                vta.skipMerge = true;
            }
#endif
            break;
        case DialogUXState::THINKING:
            vta.handleSDKStateChangeNotification(VoiceSDKState::VTA_THINKING, smartScreenEnabled, isAudioPlaying() );
            break;
        case DialogUXState::SPEAKING:
            vta.handleSDKStateChangeNotification(VoiceSDKState::VTA_SPEAKING, smartScreenEnabled,isAudioPlaying() );
#ifdef FILEAUDIO
            if (vta.fromExpecting) {
                vta.fromExpecting = false;
                vta.skipMerge = false;
            }
#endif
            break;
        case DialogUXState::FINISHED:
            XLOGD_DEBUG("Unmapped Dialog state (%d)", newState);
            break;
        default:
            XLOGD_DEBUG("Unknown State (%d)", newState);
    }
    
    prevState = newState;
}

void ThunderInputManager::onLogout()
{
    m_limitedInteraction = true;
}

void ThunderInputManager::onAuthStateChange(AuthObserverInterface::State newState, AuthObserverInterface::Error newError)
{
    m_limitedInteraction = m_limitedInteraction || (newState == AuthObserverInterface::State::UNRECOVERABLE_ERROR);
    std:string state_param = "\"" + authStateToStr(newState) + "\"";
    sendStateReport("authendication",state_param);
}

void ThunderInputManager::onCapabilitiesStateChange(
        CapabilitiesDelegateObserverInterface::State newState,
        CapabilitiesDelegateObserverInterface::Error newError,
        const std::vector< std::string > &addedOrUpdatedEndpointIds,
        const std::vector< std::string > &deletedEndpointIds)
{
    m_limitedInteraction = m_limitedInteraction || (newState == CapabilitiesDelegateObserverInterface::State::FATAL_ERROR);
}

void ThunderInputManager::onAlertStateChange(const alexaClientSDK::acsdkAlertsInterfaces::AlertObserverInterface::AlertInfo& alertInfo)
{
     switch (alertInfo.state) {

        case alexaClientSDK::acsdkAlertsInterfaces::AlertObserverInterface::State::STARTED:
            AlertActive = true;
            break;

        case alexaClientSDK::acsdkAlertsInterfaces::AlertObserverInterface::State::FOCUS_ENTERED_FOREGROUND:
            AlertActive = true;
            break;

        case alexaClientSDK::acsdkAlertsInterfaces::AlertObserverInterface::State::FOCUS_ENTERED_BACKGROUND:
            AlertActive = true;
            break;
            
        default:
            AlertActive = false;
            XLOGD_DEBUG("Alert is not active");
    }
    char sched_time[30];
    std::time_t now_c = std::chrono::system_clock::to_time_t(alertInfo.scheduledTime);
    std::tm now_tm = *std::localtime(&now_c);
    strftime(sched_time, sizeof(sched_time), "%x-%I:%M%p", &now_tm);
    
    std::string param;
    param.append("{\"type\":\"");
    param.append(alexaClientSDK::acsdkAlertsInterfaces::AlertObserverInterface::typeToString(alertInfo.type));
    param.append("\",\"label\":\"");
    param.append(alertInfo.label.value());
    param.append("\",\"scheduledTime\":\"");
    param.append(sched_time);
    param.append("\",\"currentState\":\"");
    param.append(alexaClientSDK::acsdkAlertsInterfaces::AlertObserverInterface::stateToString(alertInfo.state));
    param.append("\",\"active\":");
    param.append(AlertActive ? "true" : "false");
    param.append("}");

    sendStateReport("alert",param);     
       
}

bool ThunderInputManager::isAlertActive()
{
    return AlertActive;
    
}

std::string ThunderInputManager::playerStateToStr(alexaClientSDK::avsCommon::avs::PlayerActivity state){
    std::string retStr;
    if (state == alexaClientSDK::avsCommon::avs::PlayerActivity::IDLE)   retStr = "idle";
    else if (state == alexaClientSDK::avsCommon::avs::PlayerActivity::PLAYING) retStr = "playing";
    else if ( state == alexaClientSDK::avsCommon::avs::PlayerActivity::STOPPED)  retStr = "stopped";
    else if (state == alexaClientSDK::avsCommon::avs::PlayerActivity::PAUSED) retStr = "paused";
    else if ( state == alexaClientSDK::avsCommon::avs::PlayerActivity::FINISHED)  retStr = "finished";
    else if ( state == alexaClientSDK::avsCommon::avs::PlayerActivity::BUFFER_UNDERRUN)  retStr = "buffering";
    else retStr = "unknown";
    return retStr;
}

std::string ThunderInputManager::dialogUxStateToStr(DialogUXState state){
    std::string retStr;
    if (state == DialogUXState::IDLE)   retStr = "idle";
    else if (state == DialogUXState::LISTENING) retStr = "listening";
    else if ( state == DialogUXState::EXPECTING)  retStr = "expecting";
    else if (state == DialogUXState::THINKING) retStr = "thinking";
    else if ( state == DialogUXState::SPEAKING)  retStr = "speaking";
    else if ( state == DialogUXState::FINISHED)  retStr = "finished";
    else retStr = "unknown";
    return retStr;
}

std::string ThunderInputManager::authStateToStr(AuthObserverInterface::State state){
    std::string retStr;
    if (state == AuthObserverInterface::State::UNINITIALIZED)   retStr = "uninitialized";
    else if (state == AuthObserverInterface::State::REFRESHED) retStr = "refreshed";
    else if ( state == AuthObserverInterface::State::EXPIRED)  retStr = "expired";
    else if (state == AuthObserverInterface::State::UNRECOVERABLE_ERROR) retStr = "unrecoverable error";
    else if ( state == AuthObserverInterface::State::AUTHORIZING)  retStr = "authorizing";
    else retStr = "unknown";
    return retStr;
}

void ThunderInputManager::sendStateReport(std::string state_reporter, std::string state){
    
    std::string param;
    param.append("{\"state_reporter\":\"");
    param.append(state_reporter);
    param.append("\",\"state\":");
    param.append(state);
    param.append("}");
    avs_server_msg(param.c_str(), (unsigned long)param.length());
}

void ThunderInputManager::provideState(const alexaClientSDK::avsCommon::avs::CapabilityTag& stateProviderName, unsigned int stateRequestToken)
{
    if(m_ContextManager){
        if(stateProviderName.name != APP_STATE_REPORTER_PROPERTY) {
            m_ContextManager->provideStateUnavailableResponse(stateProviderName, stateRequestToken, false);
            return;
        }
        XLOGD_DEBUG("provide state for application state reporter =%s",m_CurrentAppState.c_str());
        m_ContextManager->provideStateResponse(stateProviderName, alexaClientSDK::avsCommon::avs::CapabilityState(m_CurrentAppState), stateRequestToken);
    } 
    
}

std::string ThunderInputManager::Get_CurrentActivityStates(void){
    std::string retStr;
    
    retStr.append("{\"dialogUX\":\"");
    retStr.append(m_currentDialogUXState);
    retStr.append("\",\"audio\":\"");
    retStr.append(isAudioPlaying() ? "playing" : "stopped");
    retStr.append("\",\"guiAPL\":\"");
    retStr.append(m_GUIActivityState);
    retStr.append("\",\"guiManager\":\"");
    retStr.append(m_GUIManagerActivityState);
    retStr.append("\",\"guiPlayer\":\"");
    retStr.append(m_GUIPlayerActivityState);
    retStr.append("\"}");
    
    return retStr;
}

