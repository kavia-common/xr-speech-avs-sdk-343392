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
#ifndef ALEXA_CLIENT_SDK_XR_MEDIAPLAYER_H_
#define ALEXA_CLIENT_SDK_XR_MEDIAPLAYER_H_

#pragma once


#include <atomic>
#include <chrono>
#include <cstdint>
#include <functional>
#include <future>
#include <memory>
#include <queue>
#include <string>
#include <thread>
#include <unordered_set>
#include <vector>


#include <AVSCommon/Utils/MediaPlayer/MediaPlayerFactoryInterface.h>
#include <AVSCommon/Utils/MediaPlayer/MediaPlayerState.h>
#include <AVSCommon/Utils/MediaPlayer/PlaybackAttributes.h>
#include <AVSCommon/Utils/MediaPlayer/PlaybackContext.h>
#include <AVSCommon/Utils/MediaPlayer/PlaybackReport.h>
#include <AVSCommon/Utils/MediaPlayer/SourceConfig.h>
#include <AVSCommon/Utils/MediaType.h>
#include <AVSCommon/Utils/Optional.h>
#include <AVSCommon/Utils/MediaPlayer/MediaPlayerObserverInterface.h>
#include <AVSCommon/Utils/RequiresShutdown.h>


typedef enum
{
	STATE_IDLE,         /**< 0  - Player is idle */
	STATE_INITIALIZING, /**< 1  - Player is initializing a particular content */
	STATE_INITIALIZED,  /**< 2  - Player has initialized for a content successfully */
	STATE_PREPARING,    /**< 3  - Player is loading all associated resources */
	STATE_PREPARED,     /**< 4  - Player has loaded all associated resources successfully */
	STATE_BUFFERING,    /**< 5  - Player is in buffering state */
	STATE_PAUSED,       /**< 6  - Playback is paused */
	STATE_SEEKING,      /**< 7  - Seek is in progress */
	STATE_PLAYING,      /**< 8  - Playback is in progress */
	STATE_STOPPING,     /**< 9  - Player is stopping the playback */
	STATE_STOPPED,      /**< 10 - Player has stopped playback successfully */
	STATE_COMPLETE,     /**< 11 - Playback completed */
	STATE_ERROR,        /**< 12 - Error encountered and playback stopped */
	STATE_RELEASED,     /**< 13 - Player has released all resources for playback */
	STATE_BLOCKED       /**< 14 - Player has blocked and cant play content*/
} FbPlayerState;

using namespace alexaClientSDK; //{
/// Forward-declare the observer class.
class MediaPlayerObserverInterface;

class XrMediaPlayer: public avsCommon::utils::RequiresShutdown
        , public std::enable_shared_from_this<XrMediaPlayer> {

    
    public:
        /// A type that identifies which source is currently being operated on.  This must be unique across all instances.
        using SourceId = uint64_t;

        /// An @c SourceId used to represent an error from calls to @c setSource().
        static const SourceId ERROR = 0;
        XrMediaPlayer();
        ~XrMediaPlayer();

        /// @name Overridden XrMediaPlayerInterface methods.
        /// @{

        SourceId setSource(
            const std::string& url,
            const std::string& audio_id,
            avsCommon::utils::mediaPlayer::PlaybackContext& playbackContext,
            std::chrono::milliseconds offset = std::chrono::milliseconds::zero(),
            bool repeat = false);

        bool play(SourceId id);
        bool stop(SourceId id);
        bool pause(SourceId id);
        bool seekTo(SourceId id, std::chrono::milliseconds location, bool fromStart) {
        return false;
        }
        bool seekTo(SourceId id, int offset_sec);
        bool stop(SourceId id, std::chrono::seconds timeToPipelineShutdown) {
        return false;
        }
        /**
         * To resume playback after a pause, call @c resume. Calling @c play
         * will reset the pipeline and source, and will not resume playback.
         */
        bool resume(SourceId id);
        //uint64_t getNumBytesBuffered() override;
        std::chrono::milliseconds getOffset(SourceId id);
        avsCommon::utils::Optional<avsCommon::utils::mediaPlayer::MediaPlayerState> getMediaPlayerState(
            SourceId id);
        void addObserver(std::shared_ptr<avsCommon::utils::mediaPlayer::MediaPlayerObserverInterface> observer);
        void removeObserver(std::shared_ptr<avsCommon::utils::mediaPlayer::MediaPlayerObserverInterface> observer);
        
            /**
         * Get @c PlaybackAttributes for the current stream being played.
         * This method only needs to be implemented if your mediaplayer supports Premium Audio.
         *
         * @return playbackAttributes The playback attributes for the current stream if premium audio is supported
         *      and it has an active source; otherwise, an empty object.
         */
        avsCommon::utils::Optional<avsCommon::utils::mediaPlayer::PlaybackAttributes> getPlaybackAttributes() {
            return avsCommon::utils::Optional<avsCommon::utils::mediaPlayer::PlaybackAttributes>();
        }

        /**
         * Get list of @c PlaybackReports for current track.
         * This method only needs to be implemented if your mediaplayer supports Premium Audio.
         *
         * @return The list of @c PlaybackReport for current track if premium audio is supported and it has an
         *      active source; otherwise, an empty list.
         */
        std::vector<avsCommon::utils::mediaPlayer::PlaybackReport> getPlaybackReports() {
            return {};
        }

        /**
         * Get fingerprint
         *
         * @return Media Player fingerprint
         */
        avsCommon::utils::Optional<avsCommon::utils::mediaPlayer::Fingerprint> getFingerprint() {
            return avsCommon::utils::Optional<avsCommon::utils::mediaPlayer::Fingerprint>();
        }

        void doShutdown() override;

        private:
            bool Initialize_remoteobject();
            void Deinitialize_remoteobject();
            bool validateId(SourceId id);
            //std::chrono::milliseconds getOffset(SourceId id);
            

};
//}
#endif
