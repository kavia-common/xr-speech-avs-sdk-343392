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

#include "MicHandler.h"
#include "../AVS_common.h"
#include <AVSCommon/Utils/Configuration/ConfigurationNode.h>

int pcm_card = 0;
       
int pcm_device = 0;

struct pcm *pcm;
struct pcm_config config;
uint8_t *buffer;

int buff_size;
int bytes_to_read;

PryonLiteV2Handle *kwd_engine;

std::shared_ptr<alexaClientSDK::avsCommon::avs::AudioInputStream::Writer> pcm_writer;
std::shared_ptr<alexaClientSDK::sampleApplications::ipcServerSampleApp::gui::GUIManager> tap_guiManager;

char* KEY_FARFIELD_SETTINGS = "farfield";
char* KEY_PCM_CARD = "card";
char* KEY_PCM_DEVICE = "device";
char* KEY_PCM_CHANNEL = "channel";
char* KEY_SAMPLE_RATE = "samplerate";
char* KEY_PERIOD_SIZE = "periodsize";
char* KEY_PERIOD_COUNT = "periodcount";
   
bool microphone_init(){
    
    XLOGD_DEBUG("Initialize Microphone\n");
    

    unsigned int pcm_open_flags;

    std::string value;
    value = getClientConfigValue(KEY_FARFIELD_SETTINGS, KEY_PCM_CARD);
    if(value.length()!=0){
        pcm_card = stoi(value.c_str());
    }
    value = getClientConfigValue(KEY_FARFIELD_SETTINGS, KEY_PCM_DEVICE);
    if(value.length()!=0){
        pcm_device = stoi(value.c_str());
    }
    
    int channel = 1;
    value = getClientConfigValue(KEY_FARFIELD_SETTINGS, KEY_PCM_CHANNEL);
    if(value.length()!=0){
        channel = stoi(value.c_str());
    }
    
    int samplerate = 16000;
    value = getClientConfigValue(KEY_FARFIELD_SETTINGS, KEY_SAMPLE_RATE);
    if(value.length()!=0){
        samplerate = stoi(value.c_str());
    }
    
    int periodsize = 10;
    value = getClientConfigValue(KEY_FARFIELD_SETTINGS, KEY_PERIOD_SIZE);
    if(value.length()!=0){
        periodsize = stoi(value.c_str());
    }
    
    int periodcount = 16;
    value = getClientConfigValue(KEY_FARFIELD_SETTINGS, KEY_PERIOD_COUNT);
    if(value.length()!=0){
        periodcount = stoi(value.c_str());
    }
    

    memset(&config, 0, sizeof(config));
    config.channels = channel;
    config.rate = samplerate;
    config.period_size = periodsize;//period_size; 
    config.period_count = periodcount;//4;//period_count;
    config.format = PCM_FORMAT_S16_LE;
    config.start_threshold = 0;
    config.stop_threshold = 0;
    config.silence_threshold = 0;

    XLOGD_DEBUG("%s channel qty %d, smaple rate %d, sample size %d \n", __FUNCTION__, config.channels, config.rate, config.period_size);

    pcm_open_flags = PCM_IN;

    pcm = pcm_open(pcm_card, pcm_device, pcm_open_flags, &config);
    if (!pcm || !pcm_is_ready(pcm)) {
        XLOGD_ERROR("Unable to open PCM device (%s)\n",
                pcm_get_error(pcm));
        return false;
    }
    
    buff_size = pcm_frames_to_bytes(pcm, pcm_get_buffer_size(pcm));
    bytes_to_read = pcm_get_buffer_size(pcm);
    buffer = (uint8_t*)malloc(buff_size);
    if (!buffer) {
        XLOGD_ERROR("Unable to allocate %u bytes\n", buff_size);
        pcm_close(pcm);
        return false;
    }
    
    return true;
    
}

void microphone_set_writter(std::shared_ptr<alexaClientSDK::avsCommon::avs::AudioInputStream::Writer> writer){
        pcm_writer = writer;
}

void microphone_set_guimanager(std::shared_ptr<alexaClientSDK::sampleApplications::ipcServerSampleApp::gui::GUIManager> guiManager){
        tap_guiManager = guiManager;
}

void microphone_initiate_tap(void){
    if(tap_guiManager){
        tap_guiManager->handleRecognizeSpeechRequest(capabilityAgents::aip::Initiator::TAP, true);
    }
    else{
        XLOGD_ERROR("tap_guiManager is nullptr");
    }
}
bool microphone_read(){
    if(pcm){
        int frames_read = pcm_readi(pcm, buffer, bytes_to_read);
        
        if((frames_read == 0) && pcm_writer)
        {
            
            write_data(buffer, buff_size);
            write_kwd_engine(buffer, buff_size);
        }
        else{
            return false;
        }
    }
    
    return true;
}

void write_data( const uint8_t data[], const uint16_t length)
{
    //XLOGD_DEBUG("AVS voice data...");

    if (pcm_writer) {
        size_t nWords = length / pcm_writer->getWordSize();
        ssize_t rc = pcm_writer->write(data, nWords);
        if (rc <= 0) {
            XLOGD_ERROR("Failed to write to stream with rc = %d", rc);
        }
    } else {
        XLOGD_ERROR("pcm_writer is null");
    }
}

bool microphone_deinit(void){
    if(buffer){
        free(buffer);
    }
    pcm_close(pcm);
}

void microphone_set_kwd_params(PryonLiteV2Handle *handle){
    if(handle){
        kwd_engine = handle;
    }
    
}
void write_kwd_engine( const uint8_t data[], const uint16_t length){
    if(kwd_engine){
        
        std::vector<int16_t> audioDataToPush;
        int samples = length / pcm_writer->getWordSize();
        //XLOGD_DEBUG("write_kwd_engine...%d %d",length,samples);
        int16_t s_data = 0;
        int word_count = 0;
        int byte_count = 0;
        for(word_count =0;word_count<samples;word_count++){
            s_data = 0;
            s_data = data[byte_count + 1] << 8 | data[byte_count];
            audioDataToPush.push_back(s_data);
            byte_count += 2;
        }
        PryonLiteStatus writeStatus = PryonLite_PushAudioSamples(kwd_engine,audioDataToPush.data(), audioDataToPush.size());
        if (writeStatus.publicCode != PRYON_LITE_ERROR_OK) {
            XLOGD_ERROR("Error (%d) in detection loop", writeStatus);
        }
    }
}   
