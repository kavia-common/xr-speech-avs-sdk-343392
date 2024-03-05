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

#include "SmartScreen.h"

#include "ThunderLogger.h"
#include "ThunderVoiceHandler.h"

#if defined(KWD_PRYON)
 #include "MicHandler.h"
#endif

#include <AVSCommon/Utils/Logger/LoggerSinkManager.h>
#include <acsdkAudioInputStream/CompatibleAudioFormat.h>
#include <IPCServerSampleApp/SampleApplicationReturnCodes.h>
#include <IPCServerSampleApp/SampleApplication.h>
#include <acsdkAudioInputStream/AudioInputStreamFactory.h>
#include <Audio/AudioFactory.h>
#include <DefaultClient/DefaultClientBuilder.h>
#include <acsdkAuthorization/AuthorizationManager.h>
#include <AVSCommon/SDKInterfaces/SpeakerManagerInterface.h>
#include <AVSCommon/SDKInterfaces/ChannelVolumeInterface.h>


/// The amount of audio data to keep in the ring buffer.
static const std::chrono::seconds AMOUNT_OF_AUDIO_DATA_IN_BUFFER = std::chrono::seconds(15);

// Share Data stream Configuraiton
static const size_t MAX_READERS = 10;
static const size_t WORD_SIZE = 2;
static const unsigned int SAMPLE_RATE_HZ = 16000;
static const unsigned int NUM_CHANNELS = 1;
//static const std::chrono::seconds AMOUNT_OF_AUDIO_DATA_IN_BUFFER = std::chrono::seconds(15);
static const size_t BUFFER_SIZE_IN_SAMPLES = (SAMPLE_RATE_HZ)*AMOUNT_OF_AUDIO_DATA_IN_BUFFER.count();

//#define KWD_PRYON

void SmartScreen::Initialize()
{
    XLOGD_DEBUG("Initializing AVSDevice...");
    bool status = true;
    XLOGD_DEBUG("logleve=%s,alexaclientconfig=%s,smartscreenconfig=%s",LOG_LEVEL,ALEXA_CLIENT_CONFIG,SMART_SCREEN_CONFIG);
    const std::string logLevel = LOG_LEVEL;
    if (logLevel.empty() == true) {
        XLOGD_ERROR("Missing log level");
        status = false;
    } else {
        status = InitSDKLogs(logLevel);
    }
 
    std::vector<std::string> jsonConfig;
    
    const std::string alexaClientConfig = ALEXA_CLIENT_CONFIG;
    if ((status == true) && (alexaClientConfig.empty() == true)) {
        XLOGD_ERROR("Missing AlexaClient config file");
        status = false;
    }
    
    const std::string alexaClientModConfig = ALEXA_CLIENT_MOD_CONFIG;
    if ((status == true) && (alexaClientModConfig.empty() != true)) {
        if((alexaClientModConfig.compare(alexaClientConfig) != 0) && (access(ALEXA_CLIENT_MOD_CONFIG, F_OK) == 0) ){
            jsonConfig.push_back(alexaClientModConfig);
        }
        else
        {
            jsonConfig.push_back(alexaClientConfig);
        }
    }
    else{
        jsonConfig.push_back(alexaClientConfig);
    }
        
    const std::string smartScreenConfig = SMART_SCREEN_CONFIG;
    if ((status == true) && (smartScreenConfig.empty() == true)) {
        XLOGD_ERROR("Missing AlexaClient config file");
        status = false;
    }
    
    //jsonConfig.push_back(alexaClientConfig);

    jsonConfig.push_back(smartScreenConfig);
        
    alexaClientSDK::sampleApplications::ipcServerSampleApp::SampleAppReturnCode returnCode = alexaClientSDK::sampleApplications::ipcServerSampleApp::SampleAppReturnCode::OK;
    do {
        if(!CreataDataStream())
        {
            XLOGD_ERROR("CreateDataStream failed.");
            break;
        }
        if (alexaClientSDK::sampleApplications::ipcServerSampleApp::SampleApplication::initialize(jsonConfig,"DEBUG9",nullptr)) {
            XLOGD_INFO("Thread AVS Initialized\n");
            if(!InitThunderInputManager())
            {
                XLOGD_ERROR("Create InitThunderInputManager failed.");
                break;
            }
            returnCode = alexaClientSDK::sampleApplications::ipcServerSampleApp::SampleApplication::run();
            XLOGD_INFO("AVS run exited...invoking AVS reset.\n");
            if(alexaClientSDK::sampleApplications::ipcServerSampleApp::SampleAppReturnCode::RESTART == returnCode){
                Deinitialize();
            }
            //AvsSmartScreen->reset();
        } else {
            XLOGD_ERROR("SmartScreen object or AvsSmartScreen->Initialize() failed.");
            returnCode = alexaClientSDK::sampleApplications::ipcServerSampleApp::SampleAppReturnCode::RESTART;
        }
    } while (alexaClientSDK::sampleApplications::ipcServerSampleApp::SampleAppReturnCode::RESTART == returnCode);
}

bool SmartScreen::CreataDataStream()
{
      
    XLOGD_INFO(" Create DataStream....");
    compatibleAudioFormat = alexaClientSDK::acsdkAudioInputStream::CompatibleAudioFormat::getCompatibleAudioFormat();

    compatibleAudioFormat->dataSigned = false;

    sharedDataStream = alexaClientSDK::acsdkAudioInputStream::AudioInputStreamFactory::createAudioInputStream(compatibleAudioFormat, WORD_SIZE, MAX_READERS, AMOUNT_OF_AUDIO_DATA_IN_BUFFER);
    if (!sharedDataStream) {
        XLOGD_ERROR("Failed to create shared data stream!");
        return false;
    }
    
    m_thunderVoiceHandler = ThunderVoiceHandler<alexaClientSDK::sampleApplications::ipcServerSampleApp::gui::GUIManager>::create(sharedDataStream, *compatibleAudioFormat);
    micWrapper = m_thunderVoiceHandler;

    v_writer = m_thunderVoiceHandler->GetWriteHandler();            
        
    if (!micWrapper) {
        return false;
    }
    #if defined(KWD_PRYON)    
        microphone_set_writter(v_writer);
    

            //auto keywordObserver = std::make_shared<alexaClientSDK::avsCommon::sdkInterfaces::KeyWordObserverInterface>(m_client, wakeWordAudioProvider);
        m_keywordDetector = PryonKeywordDetector::create(
            sharedDataStream,
            *compatibleAudioFormat,
            std::unordered_set<std::shared_ptr<alexaClientSDK::avsCommon::sdkInterfaces::KeyWordObserverInterface>>(),
            std::unordered_set<std::shared_ptr<alexaClientSDK::avsCommon::sdkInterfaces::KeyWordDetectorStateObserverInterface>>(),
            "/usr/share/WPEFramework/AVS/models/x1f8/");
        if (!m_keywordDetector) {
            XLOGD_ERROR("Failed to create keyword detector!");
            return false;
        }
            //m_kwd = m_keywordDetector;

    #endif
        
    return true;
}

bool SmartScreen::InitThunderInputManager()
  { 
    XLOGD_INFO(" InitThunderInputManager....");   
    
    contextManagerInterface = m_defaultClient->getContextManager();

    m_thunderInputManager = ThunderInputManager::create(contextManagerInterface);
    if (!m_thunderInputManager) {
        XLOGD_ERROR("Failed to create m_thunderInputManager");
        return false;
    }
    
    speakerManagerInterface = m_defaultClient->getSpeakerManager();
    speakerManagerInterface->addSpeakerManagerObserver(m_thunderInputManager);
    m_authManager->addAuthObserver(m_thunderInputManager);
    m_defaultClient->addRegistrationObserver(m_thunderInputManager);
    m_defaultClient->addMessageObserver(m_thunderInputManager);
    m_defaultClient->addAlexaDialogStateObserver(m_thunderInputManager);
    m_defaultClient->addAudioPlayerObserver(m_thunderInputManager);
    m_defaultClient->addConnectionObserver(m_thunderInputManager);
    m_defaultClient->addAlertsObserver(m_thunderInputManager);
    m_activityEventNotifier->addObserver(m_thunderInputManager);

    m_guiClient->set_auth_msg_handler(&avs_server_msg);
    
    m_audioFocusManager = m_defaultClient->getAudioFocusManager();
    
    #if defined(KWD_PRYON)
        microphone_set_guimanager(m_guiManager);
    #endif
    
    contextManagerInterface->addStateProvider(avsCommon::avs::CapabilityTag("Alexa.ApplicationStateReporter", "ForegroundApplication",  m_defaultClient->getDefaultEndpointid()), m_thunderInputManager);
    contextManagerInterface->reportStateChange(avsCommon::avs::CapabilityTag("Alexa.PowerController", "powerState",  m_defaultClient->getDefaultEndpointid()),avsCommon::avs::CapabilityState("\"ON\""),avsCommon::sdkInterfaces::AlexaStateChangeCauseType::PHYSICAL_INTERACTION);
    
    return true;
        
}
  
bool SmartScreen::InitSDKLogs(const string& logLevel)
{
    bool status = true;
    std::shared_ptr<avsCommon::utils::logger::Logger> thunderLogger = avsCommon::utils::logger::getThunderLogger();
    avsCommon::utils::logger::Level logLevelValue = avsCommon::utils::logger::Level::UNKNOWN;
    string logLevelUpper(logLevel);

    std::transform(logLevelUpper.begin(), logLevelUpper.end(), logLevelUpper.begin(), [](unsigned char c) { return std::toupper(c); });
    if (logLevelUpper.empty() == false) {
        logLevelValue = avsCommon::utils::logger::convertNameToLevel(logLevelUpper);
        if (avsCommon::utils::logger::Level::UNKNOWN == logLevelValue) {
            XLOGD_ERROR("Unknown log level");
            status = false;
        }
    } else {
        status = false;
    }

    if (status == true) {
        XLOGD_DEBUG("Running app with log level: %s", avsCommon::utils::logger::convertLevelToName(logLevelValue).c_str());
        thunderLogger->setLevel(logLevelValue);
        avsCommon::utils::logger::LoggerSinkManager::instance().initialize(thunderLogger);
    }
#if 0
    if (status == true) {
        apl::LoggerFactory::instance().initialize(std::make_shared<alexaClientSDK::sampleApplications::ipcServerSampleApp::AplCoreEngineSDKLogBridge>(alexaClientSDK::sampleApplications::ipcServerSampleApp::AplCoreEngineSDKLogBridge()));
    }

    return status;
#endif
    return true;
}

bool SmartScreen::Deinitialize()
{
    XLOGD_DEBUG("AVS Deinitialize()");
    if(m_thunderInputManager){
       m_thunderInputManager->shutdown();
    }
    if (m_aplClientBridge) {
        m_aplClientBridge->shutdown();
    }
    if (m_guiManager) {
        m_guiManager->shutdown();
    }
    if (m_guiClient) {
        m_guiClient->shutdown();
    }
    // Clean up anything that depends on the the MediaPlayers.
    m_externalMusicProviderMediaPlayersMap.clear();

    for (auto& shutdownable : m_shutdownRequiredList) {
        if (!shutdownable) {
            XLOGD_ERROR("shutdownFailed, Component requiring shutdown was null");
            continue;
        }
        shutdownable->shutdown();
    }
    
    m_sdkInit.reset();
    
    return true;
}

// Audio Transmission
void SmartScreen::Start()
{
    XLOGD_DEBUG("AVS start voice...");
    if (m_isStarted == true) {
        XLOGD_DEBUG("The audiotransmission is already started. Skipping...");
    } else {
        
        //clear if there is any active  alert
        if(m_thunderInputManager && m_thunderInputManager->isAlertActive()){
            if(m_defaultClient){
                m_defaultClient->localStopActiveAlert();
            }
            return;
        }
        else{
            XLOGD_ERROR("No Active Alert...!!!");    
        }
        
        m_isStarted = true;

        if (m_guiManager) {
            m_guiManager->handleRecognizeSpeechRequest(capabilityAgents::aip::Initiator::PRESS_AND_HOLD, true);
        } else {
            XLOGD_ERROR("m_guiManager is NULL!");
        }
    }
}

void SmartScreen::Stop()
{
    XLOGD_DEBUG("AVS stop voice...");
    if (m_isStarted == true) {
        if (m_guiManager) {
            m_guiManager->handleRecognizeSpeechRequest(capabilityAgents::aip::Initiator::PRESS_AND_HOLD, true);
        } else {
            XLOGD_ERROR("m_guiManager is NULL!");
        }

        m_isStarted = false;
    }
}


void SmartScreen::Data(const uint32_t sequenceNo, const uint8_t data[], const uint16_t length)
{
    XLOGD_DEBUG("AVS voice data...");

    if (v_writer) {
        size_t nWords = length / v_writer->getWordSize();
        ssize_t rc = v_writer->write(data, nWords);
        if (rc <= 0) {
            XLOGD_ERROR("Failed to write to stream with rc = %d", rc);
        }
    } else {
        XLOGD_ERROR("v_writer is null");
    }
}

std::string SmartScreen::GetBearerToken()
{
    return m_authManager->getAuthToken();
}

void SmartScreen::ChangeVolume(int8_t volume,bool setMute,bool mute)
{
    XLOGD_DEBUG("ChangeVolume...");
 
    static bool current_mute_status = false;
    static int8_t current_volume = volume + 1;
    
    alexaClientSDK::avsCommon::sdkInterfaces::SpeakerManagerInterface::NotificationProperties properties;
    
    if((mute != current_mute_status) || setMute)
    {
        //set mute
        XLOGD_DEBUG("Set Mute...");
        current_mute_status = mute;
        speakerManagerInterface->setMute(alexaClientSDK::avsCommon::sdkInterfaces::ChannelVolumeInterface::Type::AVS_SPEAKER_VOLUME,mute,properties);
        #ifdef SYNC_VOL_CHANGE_WITH_ALERT
        speakerManagerInterface->setMute(alexaClientSDK::avsCommon::sdkInterfaces::ChannelVolumeInterface::Type::AVS_ALERTS_VOLUME,mute,properties);
        #endif
    }
    if((volume != current_volume ) && (volume >= 0) && (volume <= 100))
    {
        //set volume
        XLOGD_DEBUG("Set volume %d...",volume);
        current_volume = volume;
        speakerManagerInterface->setVolume(alexaClientSDK::avsCommon::sdkInterfaces::ChannelVolumeInterface::Type::AVS_SPEAKER_VOLUME,volume,properties);
        #ifdef SYNC_VOL_CHANGE_WITH_ALERT
        speakerManagerInterface->setVolume(alexaClientSDK::avsCommon::sdkInterfaces::ChannelVolumeInterface::Type::AVS_ALERTS_VOLUME,volume,properties);
        #endif
    }
    
}

void SmartScreen::ChangeReport(std::string Namespace,std::string EvtName,std::string EvtValue)
{
    static bool content_chanel_acquired = false;
    if(Namespace.compare(NAMESPACE_APP_STATE_REPORTER) == 0){
        if(m_thunderInputManager){
            m_thunderInputManager->m_CurrentAppState = EvtValue;
        }
    }
    
    if(Namespace.compare("Alexa.PlaybackStateReporter") == 0){
        if(EvtName.compare("playbackState") == 0){
            if (std::string::npos != EvtValue.find("PLAYING")){
                if(m_audioFocusManager && m_thunderInputManager && (!content_chanel_acquired)){
                    XLOGD_DEBUG("Acquire content channel...!!!");
                    m_audioFocusManager->acquireChannel("Content", m_thunderInputManager, "Alexa.RemoteVideoPlayer");
                    content_chanel_acquired = true;
                }           
            }
            else if (std::string::npos != EvtValue.find("STOPPED")){
                if(m_audioFocusManager && m_thunderInputManager && content_chanel_acquired){
                    XLOGD_DEBUG("Release content channel...!!!");
                    m_audioFocusManager->releaseChannel("Content", m_thunderInputManager);
                    content_chanel_acquired = false;
                }           
            }
        }
        
    }
    
    if(contextManagerInterface && m_defaultClient){
        XLOGD_DEBUG("ChangeReport namespace=%s.. name=%s. value=%s",Namespace.c_str(),EvtName.c_str(),EvtValue.c_str());
        contextManagerInterface->reportStateChange(avsCommon::avs::CapabilityTag(Namespace, EvtName,  m_defaultClient->getDefaultEndpointid()),avsCommon::avs::CapabilityState(EvtValue),avsCommon::sdkInterfaces::AlexaStateChangeCauseType::VOICE_INTERACTION);
    }
}

void SmartScreen::ChangeDeviceSettings(char* setting_type, void* value)
{
    
    if(m_interactionManager && value){
        if(strcmp(setting_type,"locale") == 0)
        {
            m_interactionManager->setLocale(*(std::vector<std::string>*)value);
        }
        else if(strcmp(setting_type,"timezone") == 0)
        {
            m_interactionManager->setTimeZone(*(string*)value);
        }
        else
        {
            XLOGD_ERROR("Invalid device setting type");
        }
    }

}

void SmartScreen::DismissActiveAlert()
{
    
    if(m_thunderInputManager && m_thunderInputManager->isAlertActive()){
        if(m_defaultClient){
            m_defaultClient->localStopActiveAlert();
        }
    }
    return;

}

void SmartScreen::ResetLogin()
{

    if(m_interactionManager){
        m_interactionManager->resetDevice();
    }

}
