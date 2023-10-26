/*
* If not stated otherwise in this file or this component's LICENSE file the
* following copyright and licenses apply:
*
* Copyright 2023 RDK Management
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
*/


#ifndef MODULE_NAME
#define MODULE_NAME XrMediaPlayer
#endif

#include <algorithm>
#include <cmath>
#include <cstring>
#include <unordered_map>

#include <iostream>
#include <bits/stdc++.h>
#include <ctime>
#include <chrono>
#include <iomanip>
#include <sstream>
#include <string>
#include <stdio.h>
#include <stdlib.h>
#include <queue>

#include <core/core.h>
#include <websocket/websocket.h>
#include <securityagent/SecurityTokenUtil.h>

/* Declare module name */
MODULE_NAME_DECLARATION(BUILD_REFERENCE)

#define JSONRPC_SECURITY_TOKEN

#include "XrMediaPlayer/XrMediaPlayer.h"

#define MEDIA_PLAYER_PLUGIN_CALLSIGN "org.rdk.FireboltMediaPlayer.1"
#define SERVER_DETAILS "127.0.0.1:9998"

using namespace std;
using namespace WPEFramework;

/// String to identify log entries originating from this file.
const std::string TAG("XrAudioPlayer");

/**
 * Create a LogEntry using this file's TAG and the specified event string.
 *
 * @param The event string for this @c LogEntry.
 */
#define LX(event) alexaClientSDK::avsCommon::utils::logger::LogEntry(TAG, event)

using namespace alexaClientSDK; //{
    
/// A counter used to increment the source id when a new source is set.
std::atomic<XrMediaPlayer::SourceId> g_id{1};

/// A link to @c MediaPlayerInterface::ERROR.
const XrMediaPlayer::SourceId ERROR_SOURCE_ID = XrMediaPlayer::ERROR;

///Initialization status
bool Remoteobject_Initialized = false;

///current source ID
XrMediaPlayer::SourceId m_currentId;

/// Mutex used to synchronize @c operations that notify observers.
std::mutex m_operationMutex;

/// @c MediaPlayerObserverInterface instance to notify when the playback state changes.
std::unordered_set<std::shared_ptr<avsCommon::utils::mediaPlayer::MediaPlayerObserverInterface>> m_playerObservers;

/// queue to store the next songs details
queue<string> play_queue;

///FireboltMediaplayer plugin remoteobject
WPEFramework::JSONRPC::LinkType<WPEFramework::Core::JSON::IElement> *remoteObject;

/// current stream duration
int m_currentDurationms;
/// current stream position 
int m_positionms;
/// current stream playback speed 
int m_currentPlaybackspd;
/// current stream start offset 
int m_currentStartms;
/// current stream end offset
int m_currentEndms;
/// current stream playback state
int m_currentPlaybackState;
/// Flag to check the playback status
bool m_playbackStarted;
/// Flag to check the playback start event status            
bool m_playbackStartedSent;
/// Flag to check the playback finish event status  
bool m_playbackFinishedSent;
/// Flag to check the current stream pause status  
bool m_isPaused;
/// Flag to check the playback ready event status
bool m_playbackReadySend;
/// Flag to to process the playback events from FB player
bool m_ProcessplaybackEvents;        
/// Stream offset before we teardown the pipeline
std::chrono::milliseconds m_offsetBeforeTeardown;
/// Stream current offset
std::chrono::milliseconds m_currentIdOffset;

/// Get the current stream offset
std::chrono::milliseconds getOffsetInternal(XrMediaPlayer::SourceId id);
/// Get the media player state
avsCommon::utils::mediaPlayer::MediaPlayerState getMediaPlayerStateInternal(XrMediaPlayer::SourceId id);
/// Clear the current stream details
void tearDownPlayerElements(bool notifyStop);

/// Callback function on FB player playback start event
void onplaybackStarted(const JsonObject& parameters);
/// Callback function on FB player playback state event
void onplaybackStateChanged(const JsonObject& parameters);
/// Callback function on FB Player playback process event
void onplaybackProgressUpdate(const JsonObject& parameters);
/// Callback function on FB Player playback failed event
void onplaybackFailed(const JsonObject& parameters);


///Sends the playback started notification to the observer.
void sendPlaybackStarted();

///Sends the playback finished notification to the observer.
void sendPlaybackFinished();

/// Sends the playback paused notification to the observer.
 //void sendPlaybackPaused();

///Sends the playback resumed notification to the observer.
//void sendPlaybackResumed();

///Sends the playback stopped notification to the observer.
void sendPlaybackStopped();

/**
* Sends the playback error notification to the observer.
*
* @param type The error type.
* @param error The error details.
*/
void sendPlaybackError(
     const alexaClientSDK::avsCommon::utils::mediaPlayer::ErrorType& type,
     const std::string& error);


///Sends the buffering complete notification to the observer.
void sendBufferingComplete();

#ifdef JSONRPC_SECURITY_TOKEN
	#define MAX_LENGTH 1024
	string sToken;
#endif


XrMediaPlayer::XrMediaPlayer():
        avsCommon::utils::RequiresShutdown{"XrMediaPlayer"}{

}

XrMediaPlayer::~XrMediaPlayer(){
    printf("XrMediaPlayer destructor called..!! \n");
    //Deinitialize_remoteobject();
}

void XrMediaPlayer::doShutdown(){
    
    Deinitialize_remoteobject();
    std::lock_guard<std::mutex> lock{m_operationMutex};
    m_playerObservers.clear();
}


bool XrMediaPlayer::Initialize_remoteobject(){

    
	string query;
    WPEFramework::Core::SystemInfo::SetEnvironment(_T("THUNDER_ACCESS"), (_T(SERVER_DETAILS)));
	
	#ifdef JSONRPC_SECURITY_TOKEN
	if (sToken.empty())
	{
		unsigned char buffer[MAX_LENGTH] = {0};
		int ret = GetSecurityToken(MAX_LENGTH,buffer);
		if(ret > 0)
		{
		    sToken = (char*)buffer;
			query = "token=" + sToken;
		}
	}
	else
	{
		query = "token=" + sToken;
	}
	#endif // JSONRPC_SECURITY_TOKEN
    
	if(remoteObject == NULL)
	{
		#ifdef JSONRPC_SECURITY_TOKEN
			remoteObject = new WPEFramework::JSONRPC::LinkType<WPEFramework::Core::JSON::IElement>(_T(MEDIA_PLAYER_PLUGIN_CALLSIGN), _T(""), false, query);
		#else
			remoteObject = new WPEFramework::JSONRPC::LinkType<WPEFramework::Core::JSON::IElement>(_T(MEDIA_PLAYER_PLUGIN_CALLSIGN), _T(""), false, _T(""));
		#endif
	}
    
    if(remoteObject)
    {
        //Initialize mediaplayer
        JsonObject params;
        JsonObject result;
        bool res = false;
        
        params["id"] = "XrMediaPlayer";
        
        remoteObject->Invoke<JsonObject, JsonObject>(2000, _T("create"), params, result);
        if (result.HasLabel("success")) {
         
           res = result["success"].Boolean();
           
            if(!res)
            {
                return false;
            }
        }
       
        
        //subscribe events
        if(remoteObject->Subscribe<JsonObject>(1000, _T("playbackStarted"), &onplaybackStarted) != Core::ERROR_NONE) {
            
            return false;
        }
        
        if(remoteObject->Subscribe<JsonObject>(1000, _T("playbackStateChanged"), &onplaybackStateChanged) != Core::ERROR_NONE) {
            
            return false;
        }
     
        if(remoteObject->Subscribe<JsonObject>(1000, _T("playbackProgressUpdate"), &onplaybackProgressUpdate) != Core::ERROR_NONE) {
            
            return false;
        }
        
        if(remoteObject->Subscribe<JsonObject>(1000, _T("playbackFailed"), &onplaybackFailed) != Core::ERROR_NONE) {
            
            return false;
        }    
    
    }
    else
    {
        return false;
    }
    
    return true;
}

void XrMediaPlayer::Deinitialize_remoteobject(){
    
    if(remoteObject){
        //Deinitialize mediaplayer
        JsonObject params;
        JsonObject result;
        
        params["id"] = "XrMediaPlayer";
        
        remoteObject->Invoke<JsonObject, JsonObject>(2000, _T("release"), params, result);
        
        remoteObject->Unsubscribe(1000, _T("playbackStarted"));
        remoteObject->Unsubscribe(1000, _T("playbackStateChanged"));
        remoteObject->Unsubscribe(1000, _T("playbackProgressUpdate"));
        delete remoteObject;
    }
    
}

bool XrMediaPlayer::validateId(SourceId id) {

    if (id != m_currentId) {
        ACSDK_ERROR(
            LX("validateSourceAndIdFailed").d("name", RequiresShutdown::name()).d("reason", "sourceIdMismatch"));
        return false;
    }
    return true;
}

XrMediaPlayer::SourceId XrMediaPlayer::setSource(
    const std::string& url,
    const std::string& audio_id,
    avsCommon::utils::mediaPlayer::PlaybackContext& playbackContext,
    std::chrono::milliseconds offset,
    bool repeat) {
    ACSDK_DEBUG9(LX("setSourceForUrlCalled..!!!").d("name", RequiresShutdown::name()).sensitive("url", url));
    std::chrono::seconds offset_seconds = std::chrono::duration_cast<std::chrono::seconds> (offset);
    SourceId src_Id = g_id.fetch_add(1);
    string q_str;
    JsonObject q_json;
    q_json["id"] = (uint64_t)src_Id;
    q_json["url"] = url;
    q_json["audio_id"] = audio_id;
    q_json["offset"] = offset_seconds.count();
    auto isValid = avsCommon::utils::mediaPlayer::validatePlaybackContextHeaders(&playbackContext);
    if (isValid.first && isValid.second) {
        std::string customLicenseHeader;
        customLicenseHeader.append("content-type: application/json;User-Agent: RDK_Reference_VA/1 com.rdk.fireboltmediaplayer/1;x-amz-music-asin:");
        customLicenseHeader.append(playbackContext.keyConfig["x-amz-music-asin"]);
        customLicenseHeader.append(";x-amz-music-rid:");
        customLicenseHeader.append(playbackContext.keyConfig["x-amz-music-rid"]);
        customLicenseHeader.append(";x-amz-music-customer-id:");
        customLicenseHeader.append(playbackContext.keyConfig["x-amz-music-customer-id"]);
        customLicenseHeader.append(";Cookie:");
        customLicenseHeader.append(playbackContext.keyConfig["Cookie"]);
        customLicenseHeader.append(";x-amz-music-drm-type:");
        customLicenseHeader.append(playbackContext.keyConfig["x-amz-music-drm-type"]);
        customLicenseHeader.append(";x-amz-music-device-id:");
        customLicenseHeader.append(playbackContext.keyConfig["x-amz-music-device-id"]);
        customLicenseHeader.append(";x-amz-music-device-type:");
        customLicenseHeader.append(playbackContext.keyConfig["x-amz-music-device-type"]);
        customLicenseHeader.append(";x-amz-target:");
        customLicenseHeader.append(playbackContext.keyConfig["x-amz-target"]);
        customLicenseHeader.append(";Authorization:");
        customLicenseHeader.append(playbackContext.keyConfig["Authorization"]);

        std::string customHeader;
        customHeader.append("Cookie:");
        customHeader.append(playbackContext.audioSegmentConfig["Cookie"]);
        customHeader.append(";User-Agent: RDK_Reference_VA/1 com.rdk.fireboltmediaplayer/1");

        q_json["customLicenseHeader"] = customLicenseHeader;
        q_json["customHeader"] = customHeader;
        q_json["licenseSvrURL"] = "https://music.amazon.com/NA/api/dmlvs/v1/getLicenseForPlaybackV3";

    }
    else{
        q_json["customLicenseHeader"] = "";
        q_json["customHeader"] = "";
        q_json["licenseSvrURL"] = "";
    }
    q_json.ToString(q_str);
    play_queue.push(q_str);
    if(!Remoteobject_Initialized){
        if(Initialize_remoteobject()){
            Remoteobject_Initialized = true;
        }
        else{
            return ERROR_SOURCE_ID;
        }     
    }
   
    return src_Id;
    
}

bool XrMediaPlayer::play(XrMediaPlayer::SourceId id) {
    ACSDK_DEBUG9(LX("playCalled").d("name", RequiresShutdown::name()));
    
    m_playbackStartedSent = false;
    m_playbackReadySend = false;
    int offset_seconds = 0;
    m_ProcessplaybackEvents = true;
    if(remoteObject){
        if(m_currentId != id){
            ACSDK_DEBUG9(LX("current id not match with source id load the url for the id").d("name", RequiresShutdown::name()));
            m_currentId = id;
            if(!play_queue.empty()){
                string q_str;
                string url;
                string a_id;
                string customLicenseHeader;
                string customHeader;
                string LicenseURL;
                JsonObject q_params;
                uint64_t src_id = 0;
                
                while((!play_queue.empty()) && (m_currentId != (SourceId)src_id)){
                    q_str = play_queue.front();
                    q_params.FromString(q_str);
                    ACSDK_DEBUG9(LX("Retrived queue data..!!!").d("name", RequiresShutdown::name()).d("data", q_str));
                    src_id = q_params["id"].Number();
                    url = q_params["url"].String();
                    a_id = q_params["audio_id"].String();
                    offset_seconds = q_params["offset"].Number();
                    customLicenseHeader = q_params["customLicenseHeader"].String();
                    customHeader = q_params["customHeader"].String();
                    LicenseURL = q_params["licenseSvrURL"].String();
                    play_queue.pop();
                }
                if(m_currentId == (SourceId)src_id){
                    if(!LicenseURL.empty()){
                       JsonObject Drmconfig_params;
                       JsonObject Drmconfig_result;
                       bool result = false;
                       Drmconfig_params["id"] = "XrMediaPlayer";
                       Drmconfig_params["com.widevine.alpha"] = LicenseURL;
                       //if(!LicenseURL.empty()){
                       Drmconfig_params["preferredKeysystem"] = "com.widevine.alpha";
                       
                       remoteObject->Invoke<JsonObject, JsonObject>(2000, _T("setDRMConfig"), Drmconfig_params, Drmconfig_result);

                       if (Drmconfig_result.HasLabel("success")) {

                          result = Drmconfig_result["success"].Boolean();

                          if(!result)
                          {
                              return false;
                          }
                        }
                    }

                    JsonObject config_params;
                    JsonObject config_result;
                    bool result = false;
                    config_params["id"] = "XrMediaPlayer";
                    if(url.find("DashDrm.mpd") != string::npos){
                        config_params["AudioOnlyPb"] = true;
                    }
                    else{
                        config_params["AudioOnlyPb"] = false;
                    }
                    config_params["customLicenseHeader"] = customLicenseHeader;
                    config_params["customHeader"] = customHeader;

                    remoteObject->Invoke<JsonObject, JsonObject>(2000, _T("initConfig"), config_params, config_result);

                    if (config_result.HasLabel("success")) {

                        result = config_result["success"].Boolean();

                        if(!result)
                        {
                            return false;
                        }
                    }
                    JsonObject load_params;
                    JsonObject load_result;
                    bool res = false;
                    
                    load_params["id"] = "XrMediaPlayer";
                    load_params["url"] = url;
                    load_params["autoplay"] = true;                    
                    remoteObject->Invoke<JsonObject, JsonObject>(2000, _T("load"), load_params, load_result);

                    if (load_result.HasLabel("success")) {
                     
                       res = load_result["success"].Boolean();
                       
                        if(!res)
                        {
                            return false;
                        }
                    }
                    /*Start from the offset*/
                    if(offset_seconds != 0){
                        m_ProcessplaybackEvents = false;
                        this_thread::sleep_for(chrono::milliseconds(600) );
                        ACSDK_DEBUG9(LX("Resume the playback from previous point through seek !!!").d("name", RequiresShutdown::name()));
                        if(!seekTo(m_currentId,offset_seconds)){
                            return false;
                        }
                        /* workarround for Fb player seek issue*/
                        if((url.find(".mp3") != string::npos) || (url.find(".mp4") != string::npos) || (url.find(".wav") != string::npos) || (url.find(".mpd") != string::npos)){
                            ACSDK_DEBUG9(LX("Audio file URL detected !!!").d("name", RequiresShutdown::name()));
                            if(!pause(m_currentId)){
                                return false;
                            }
                            this_thread::sleep_for(chrono::milliseconds(600) );
                            m_ProcessplaybackEvents = true;
                            
                            JsonObject params;
                            JsonObject result;
                            bool res = false;
                            
                            params["id"] = "XrMediaPlayer";        
                            remoteObject->Invoke<JsonObject, JsonObject>(2000, _T("play"), params, result);
                            if (result.HasLabel("success")) {
                             
                               res = result["success"].Boolean();
                               
                                if(!res)
                                {
                                    return false;
                                }
                            }
                        }
                        else{
                            m_ProcessplaybackEvents = true;
                        }
                    }
                  
                }
                else
                {
                   return false; 
                }
                
            }
            else
            {
                return false;
            }
        }
        
    }
    else{
        return false;
    }
    
    return true;
}

bool XrMediaPlayer::stop(XrMediaPlayer::SourceId id) {
    ACSDK_DEBUG9(LX("stopCalled").d("name", RequiresShutdown::name()));

    pause(id);
    
    if(remoteObject && validateId(id)){
        //Initialize mediaplayer
        JsonObject params;
        JsonObject result;
        bool res = false;
        
        params["id"] = "XrMediaPlayer";        
        remoteObject->Invoke<JsonObject, JsonObject>(2000, _T("stop"), params, result);
        if (result.HasLabel("success")) {
         
           res = result["success"].Boolean();
           
            if(res)
            {
                return true;
            }
        }

    }
    
    return false;
    
}

bool XrMediaPlayer::pause(XrMediaPlayer::SourceId id) {
    ACSDK_DEBUG9(LX("pausedCalled").d("name", RequiresShutdown::name()));

    if(remoteObject && validateId(id)){
        //Initialize mediaplayer
        JsonObject params;
        JsonObject result;
        bool res = false;
        
        params["id"] = "XrMediaPlayer";        
        remoteObject->Invoke<JsonObject, JsonObject>(2000, _T("pause"), params, result);
        if (result.HasLabel("success")) {
         
           res = result["success"].Boolean();
           
            if(res)
            {
                return true;
            }
        }
    }
    
    return false;
}

bool XrMediaPlayer::resume(XrMediaPlayer::SourceId id) {
    ACSDK_DEBUG9(LX("resumeCalled").d("name", RequiresShutdown::name()));

    if(remoteObject && validateId(id)){
        //Initialize mediaplayer
        JsonObject params;
        JsonObject result;
        bool res = false;
        
        params["id"] = "XrMediaPlayer";        
        remoteObject->Invoke<JsonObject, JsonObject>(2000, _T("play"), params, result);
        if (result.HasLabel("success")) {
         
           res = result["success"].Boolean();
           
            if(res)
            {
                return true;
            }
        }
    }
    
    return false;
}


bool XrMediaPlayer::seekTo(XrMediaPlayer::SourceId id, int offset_sec) {
    ACSDK_DEBUG9(LX("seekTo").d("name", RequiresShutdown::name()));
    if(remoteObject && validateId(id)){
        //Initialize mediaplayer
        JsonObject params;
        JsonObject result;
        bool res = false;

        
        params["id"] = "XrMediaPlayer";
        params["positionSec"] = offset_sec;
        remoteObject->Invoke<JsonObject, JsonObject>(2000, _T("seek"), params, result);
        if (result.HasLabel("success")) {
         
           res = result["success"].Boolean();
           
            if(res)
            {
                return true;
            }
        }
    }
    
    return false;
}


std::chrono::milliseconds XrMediaPlayer::getOffset(XrMediaPlayer::SourceId id) {
    ACSDK_DEBUG9(LX("getOffsetCalled").d("name", RequiresShutdown::name()));
    
    if(id != m_currentId) {
        return m_offsetBeforeTeardown;
    }

    return getOffsetInternal(id);
}

avsCommon::utils::Optional<avsCommon::utils::mediaPlayer::MediaPlayerState> XrMediaPlayer::getMediaPlayerState(XrMediaPlayer::SourceId id) {
    auto state = getMediaPlayerStateInternal(id);
    return avsCommon::utils::Optional<avsCommon::utils::mediaPlayer::MediaPlayerState>(state);
}

void XrMediaPlayer::addObserver(std::shared_ptr<avsCommon::utils::mediaPlayer::MediaPlayerObserverInterface> observer) {
    if (nullptr == observer) {
        ACSDK_ERROR(LX("addObserverCalled").m("nullObserver"));
        return;
    }

    ACSDK_DEBUG9(LX("addObserverCalled").d("name", RequiresShutdown::name()));
    std::lock_guard<std::mutex> lock{m_operationMutex};
    m_playerObservers.insert(observer);
}

void XrMediaPlayer::removeObserver(std::shared_ptr<avsCommon::utils::mediaPlayer::MediaPlayerObserverInterface> observer) {
    if (nullptr == observer) {
        ACSDK_ERROR(LX("removeObserverCalled").m("nullObserver"));
        return;
    }

    ACSDK_DEBUG9(LX("removeObserverCalled").d("name", RequiresShutdown::name()));
    std::lock_guard<std::mutex> lock{m_operationMutex};
    m_playerObservers.erase(observer);
}

//}

void onplaybackStarted(const JsonObject& parameters){
    std::string response_str;
    parameters.ToString(response_str);
    m_playbackStarted = true;
    ACSDK_DEBUG9(LX("onplaybackStarted"));
}

void onplaybackStateChanged(const JsonObject& parameters){

    std::string response_str;
    parameters.ToString(response_str);
    ACSDK_DEBUG9(LX("onplaybackStateChanged response").d("name","XrMediaPlayer").d("response", response_str));
    if(parameters.HasLabel("XrMediaPlayer") && m_ProcessplaybackEvents) {
        JsonObject event = parameters["XrMediaPlayer"].Object();
        if(event.HasLabel("state")){
            
            m_currentPlaybackState= event["state"].Number();
            ACSDK_DEBUG9(LX("Playback m_currentPlaybackState value").d("name","XrMediaPlayer").d("state", m_currentPlaybackState));
            
            switch(m_currentPlaybackState){
                case FbPlayerState::STATE_INITIALIZING:
                case FbPlayerState::STATE_INITIALIZED:
                case FbPlayerState::STATE_PREPARING:
                case FbPlayerState::STATE_PREPARED:
                case FbPlayerState::STATE_BUFFERING:{
                    //playback ready
                    m_playbackStarted = true;
                    if(!m_playbackReadySend){
                        sendBufferingComplete();
                        m_playbackReadySend = true;
                    }
                    if (!m_playbackStartedSent) {
                            sendPlaybackStarted();
                    }
                    break;
                }
                
                case FbPlayerState::STATE_PAUSED:{
                    if (!m_isPaused) {
                        //sendPlaybackPaused();
                        sendPlaybackStopped();
                        m_isPaused = true;
                        m_playbackStarted = false;
                    }
                    break;
                }
                
                case FbPlayerState::STATE_PLAYING:{
                    //resume playnack
                    if(m_isPaused){
                        //sendPlaybackResumed();
                        //m_playbackReadySend = true;
                        m_playbackStarted = true;
                        if(!m_playbackReadySend){
                            sendBufferingComplete();
                            m_playbackReadySend = true;
                        }
                        if (!m_playbackStartedSent) {
                            sendPlaybackStarted();
                        }
                    }
                    break;
                }
                
                case FbPlayerState::STATE_STOPPING:
                case FbPlayerState::STATE_STOPPED:
                case FbPlayerState::STATE_COMPLETE:
                case FbPlayerState::STATE_RELEASED:{
                    //playback completed
                    m_playbackStarted = false;
                    //sendPlaybackStopped();
                    sendPlaybackFinished();
                    break;
                }
                
                case FbPlayerState::STATE_ERROR:
                case FbPlayerState::STATE_BLOCKED:{
                    //playback error
                    m_playbackStarted = false;
                    std::string error_description = "FB Player: playabck error";
                    sendPlaybackError(avsCommon::utils::mediaPlayer::ErrorType::MEDIA_ERROR_INTERNAL_DEVICE_ERROR, error_description);
                    break;
                }
                
                case FbPlayerState::STATE_IDLE:{
                    //playback idle
                    if(m_playbackStarted){
                        sendPlaybackStopped();
                        //sendPlaybackFinished();
                        m_playbackStarted = false; 
                    }
                    break;
                }
                
                default:
                    break;
                    
            }
            
        }       
    }
   
}

void onplaybackProgressUpdate(const JsonObject& parameters){
    std::string response_str;
    parameters.ToString(response_str);
    ACSDK_DEBUG9(LX("onplaybackProgressUpdate response").d("name","XrMediaPlayer").d("response", response_str));
    if(parameters.HasLabel("XrMediaPlayer")) {

        JsonObject event = parameters["XrMediaPlayer"].Object();
        if(event.HasLabel("durationMiliseconds")){
            
            m_currentDurationms = event["durationMiliseconds"].Number();
        }
        
        if(event.HasLabel("positionMiliseconds")){
            
            m_positionms = event["positionMiliseconds"].Number();
        }
        
        if(event.HasLabel("playbackSpeed")){
            
            m_currentPlaybackspd = event["playbackSpeed"].Number();
        }
        
        if(event.HasLabel("startMiliseconds")){
            
            m_currentStartms = event["startMiliseconds"].Number();
        }
        
        if(event.HasLabel("endMiliseconds")){
            
            m_currentEndms = event["endMiliseconds"].Number();
        }
    }
    
}

void onplaybackFailed(const JsonObject& parameters){
    std::string response_str;
    parameters.ToString(response_str);
    ACSDK_DEBUG9(LX("onplaybackFailed response").d("name","XrMediaPlayer").d("response", response_str));
    std::string error_description;
    if(parameters.HasLabel("XrMediaPlayer")) {
        JsonObject event = parameters["XrMediaPlayer"].Object();
        if(event.HasLabel("description")){
            
            error_description = event["description"].String();
        }
    }
    sendPlaybackError(avsCommon::utils::mediaPlayer::ErrorType::MEDIA_ERROR_INTERNAL_DEVICE_ERROR, error_description);
}


void tearDownPlayerElements(bool notifyStop) {
    
    ACSDK_DEBUG9(LX("tearDownTransientPipelineElements").d("name", "XrMediaPlayer"));
    m_offsetBeforeTeardown = m_currentIdOffset;
    if (notifyStop) {
        sendPlaybackStopped();
    }
    m_currentId = ERROR_SOURCE_ID;
    m_playbackStartedSent = false;
    m_playbackFinishedSent = false;
    m_isPaused = false;
   
}

void sendPlaybackStarted() {
    m_isPaused = false;
    std::lock_guard<std::mutex> lock{m_operationMutex};
    /*if (isShutdown()) {
        return;
    }*/

    if (!m_playbackStartedSent) {
        ACSDK_DEBUG(LX("callingOnPlaybackStarted").d("name",  "XrMediaPlayer").d("currentId", m_currentId));
        m_playbackStartedSent = true;
        //m_playPending = false;
        const avsCommon::utils::mediaPlayer::MediaPlayerState state = getMediaPlayerStateInternal(m_currentId);
        for (const auto& observer : m_playerObservers) {
            observer->onPlaybackStarted(m_currentId, state);
        }
    }
}

void sendPlaybackFinished() {
    std::lock_guard<std::mutex> lock{m_operationMutex};
    if (ERROR_SOURCE_ID == m_currentId) {
        return;
    }

    m_isPaused = false;
    m_playbackStartedSent = false;
    if (!m_playbackFinishedSent) {
        m_playbackFinishedSent = true;
        ACSDK_DEBUG(LX("callingOnPlaybackFinished").d("name",  "XrMediaPlayer").d("currentId", m_currentId));
        const avsCommon::utils::mediaPlayer::MediaPlayerState state = getMediaPlayerStateInternal(m_currentId);
        for (const auto& observer : m_playerObservers) {
            observer->onPlaybackFinished(m_currentId, state);
        }
    }

    tearDownPlayerElements(false);
}

void sendPlaybackStopped() {

    std::lock_guard<std::mutex> lock{m_operationMutex};
    if (ERROR_SOURCE_ID == m_currentId) {
        return;
    }
    ACSDK_DEBUG(LX("callingOnPlaybackStopped").d("name",  "XrMediaPlayer").d("currentId", m_currentId));
    if (ERROR_SOURCE_ID != m_currentId) {
        const avsCommon::utils::mediaPlayer::MediaPlayerState state = getMediaPlayerStateInternal(m_currentId);
        for (const auto& observer : m_playerObservers) {
            observer->onPlaybackStopped(m_currentId, state);
        }
    }
    //tearDownPlayerElements(false);
    m_offsetBeforeTeardown = m_currentIdOffset;
    m_playbackStartedSent = false;
    m_playbackFinishedSent = false;
    m_ProcessplaybackEvents =  false;
}

void sendPlaybackError(const avsCommon::utils::mediaPlayer::ErrorType& type, const std::string& error) {
    std::lock_guard<std::mutex> lock{m_operationMutex};
    if (ERROR_SOURCE_ID == m_currentId) {
        return;
    }

    ACSDK_DEBUG(LX("callingOnPlaybackError")
                    .d("name", "XrMediaPlayer")
                    .d("type", type)
                    .d("error", error)
                    .d("currentId", m_currentId));

    const avsCommon::utils::mediaPlayer::MediaPlayerState state = getMediaPlayerStateInternal(m_currentId);
    for (const auto& observer : m_playerObservers) {
        observer->onPlaybackError(m_currentId, type, error, state);
    }
    tearDownPlayerElements(false);
}

void sendBufferingComplete() {
    std::lock_guard<std::mutex> lock{m_operationMutex};
    if (ERROR_SOURCE_ID == m_currentId) {
        return;
    }

    ACSDK_DEBUG(LX("callingOnBufferingComplete").d("name",  "XrMediaPlayer").d("currentId", m_currentId));
    const avsCommon::utils::mediaPlayer::MediaPlayerState state = getMediaPlayerStateInternal(m_currentId);
    for (const auto& observer : m_playerObservers) {
        observer->onBufferingComplete(m_currentId, state);
    }
}

std::chrono::milliseconds getOffsetInternal(XrMediaPlayer::SourceId id) {
    std::chrono::milliseconds startStreamingPoint = std::chrono::milliseconds(m_currentStartms);
    m_currentIdOffset = startStreamingPoint + std::chrono::milliseconds(m_positionms);
    return m_currentIdOffset;
}

avsCommon::utils::mediaPlayer::MediaPlayerState getMediaPlayerStateInternal(XrMediaPlayer::SourceId id) {
    const std::chrono::milliseconds offset = getOffsetInternal(id);
    avsCommon::utils::mediaPlayer::MediaPlayerState state =  avsCommon::utils::mediaPlayer::MediaPlayerState(offset);
    return state;
}

