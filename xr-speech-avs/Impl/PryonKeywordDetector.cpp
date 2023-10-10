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

#include "PryonKeywordDetector.h"

#include "CompatibleAudioFormat.h"

#include "MicHandler.h"

#include "../AVS_common.h"

#include <AVSCommon/Utils/Configuration/ConfigurationNode.h>
#include <AVSCommon/Utils/Logger/Logger.h>
#include <sys/stat.h>

#include <memory>


using namespace alexaClientSDK::avsCommon;
using namespace alexaClientSDK::avsCommon::avs;
using namespace alexaClientSDK::avsCommon::sdkInterfaces;
using namespace alexaClientSDK::avsCommon::utils::logger;

static const size_t HERTZ_PER_KILOHERTZ = 1000;
const std::chrono::milliseconds TIMEOUT_FOR_READ_CALLS = std::chrono::milliseconds(1000);

static const std::string DEFAULT_LOCALE = "en-US";
char* KEY_MODEL_LOCALES = "defaultLocale";
char* KEY_DEVICE_SETTINGS = "deviceSettings";
static constexpr const char* DETECTION_KEYWORD = "ALEXA";
static constexpr const uint32_t DETECTION_TRESHOLD = 300;

std::unique_ptr<PryonKeywordDetector> PryonKeywordDetector::create(
        std::shared_ptr<AudioInputStream> stream,
        utils::AudioFormat audioFormat,
        std::unordered_set<std::shared_ptr<KeyWordObserverInterface>> keyWordObservers,
        std::unordered_set<std::shared_ptr<KeyWordDetectorStateObserverInterface>>
            KeyWordDetectorStateObservers,
        const std::string& pathToModelFile,
        std::chrono::milliseconds msToPushPerIteration) {
    //std::lock_guard<std::mutex> lock{g_lock};
    if (!stream) {
        XLOGD_ERROR("Failed to create PryonKeywordDetector: stream is nullptr");
        return nullptr;
    }
    if (!AudioFormatCompatibility::IsCompatible(audioFormat)) {
        return nullptr;
    }

    microphone_init();

    std::unique_ptr<PryonKeywordDetector> detector(
        new PryonKeywordDetector(stream, keyWordObservers, KeyWordDetectorStateObservers, audioFormat, msToPushPerIteration));
    if (!detector->Initialize(pathToModelFile)) {
        XLOGD_ERROR("Failed to initialize PryonKeywordDetector");
        return nullptr;
    }
    return detector;
}

PryonKeywordDetector::~PryonKeywordDetector()
{
    m_isShuttingDown = true;

    PryonLiteStatus error = PryonLite_Destroy(&m_engine);
    if (error.publicCode != PRYON_LITE_ERROR_OK) {
        XLOGD_ERROR("Failed to destroy PryonLiteEngine");
    }

    if(m_modelBuffer){
        free(m_modelBuffer);
    }
}

PryonKeywordDetector::PryonKeywordDetector(
    std::shared_ptr<AudioInputStream> stream,
    std::unordered_set<std::shared_ptr<KeyWordObserverInterface>> keyWordObservers,
    std::unordered_set<std::shared_ptr<KeyWordDetectorStateObserverInterface>> keyWordDetectorStateObservers,
    utils::AudioFormat audioFormat,
    std::chrono::milliseconds msToPushPerIteration)
    : AbstractKeywordDetector(keyWordObservers, keyWordDetectorStateObservers)
    , m_isShuttingDown{ false }
    , m_stream{ stream }
    , m_streamReader{ nullptr }
    , m_detectionThread{}
    , m_maxSamplesPerPush((audioFormat.sampleRateHz / HERTZ_PER_KILOHERTZ) * msToPushPerIteration.count())
    , m_config{}
    , m_modelBuffer{ nullptr }
    , m_beginIndexOfStreamReader{0}
    , m_bufferOverrunJumpCounter{0}
    , m_engine{nullptr}
{
}

bool PryonKeywordDetector::Initialize(const std::string& modelFilePath)
{
    m_streamReader = m_stream->createReader(AudioInputStream::Reader::Policy::BLOCKING);
    if (!m_streamReader) {
        XLOGD_ERROR("Failed to initialize PryonKeywordDetector: m_streamReader is nullptr");
        return false;
    }

    //int enableVadEvent = 0;
    m_config = PryonLiteWakewordConfig_Default;
    // to do find locale from config file
        
    std::string defaultlocale = getClientConfigValue(KEY_DEVICE_SETTINGS, KEY_MODEL_LOCALES);
     
    std::string localizedModelFilepath = modelFilePath + "X." + defaultlocale +".alexa.bin";

    // read the model bin file
    int read_ret;
    int modelfile_size=0;
    struct stat bytes;
    XLOGD_DEBUG("model file path %s",localizedModelFilepath.c_str());
    FILE* modelFile = NULL;
    bzero(&bytes,sizeof(bytes));
    stat(localizedModelFilepath.c_str(),&bytes);// get model bin file zixe
    modelFile = fopen(localizedModelFilepath.c_str(), "rb"); // open the bin file
    size_t total_size = bytes.st_size + 10;
    m_modelBuffer = (uint8_t*)malloc(total_size); // allocate memory to buffer
    bzero(m_modelBuffer,total_size); // set to zero
    do{
       read_ret = fread(m_modelBuffer + modelfile_size, 1, bytes.st_size, modelFile); //read the file till fread returns zero
       modelfile_size += read_ret;
    }while(read_ret != 0);

    fclose(modelFile);
        
    m_config.model = m_modelBuffer;
    m_config.sizeofModel = (size_t)modelfile_size;
    m_config.userData = reinterpret_cast<void*>(this);
    m_config.detectThreshold = DETECTION_TRESHOLD;
    m_config.useVad = false;
    m_config.apiVersion = PRYON_LITE_API_VERSION;
    engineConfig.fingerprinter = NULL;
    engineConfig.ww = &m_config;

    engineEventConfig.enableFingerprintMatchEvent = 0;
    engineEventConfig.enableVadEvent = false;
    engineEventConfig.enableWwEvent = 1;

    PryonLiteStatus error = PryonLite_GetConfigAttributes(&engineConfig, &engineEventConfig, &configAttributes);
    if (error.publicCode != PRYON_LITE_ERROR_OK) {
        XLOGD_ERROR("PryonLite_GetConfigAttributes failed");
        return false;
    }
        
    XLOGD_DEBUG("PryonLite_GetConfigAttributes %d",configAttributes.requiredMem);
          
    m_engineMem.resize(configAttributes.requiredMem);

    error = PryonLite_Initialize(&engineConfig, &m_engine, resultCallback, &engineEventConfig, m_engineMem.data(), configAttributes.requiredMem);
    if (error.publicCode != PRYON_LITE_ERROR_OK) {
        XLOGD_ERROR("Failed to initialize PryonLiteDecoder");
        return false;
    }
        
    XLOGD_DEBUG("PryonLite_Initialize");

    error = PryonLiteWakeword_SetDetectionThreshold(m_engine.ww, DETECTION_KEYWORD, m_config.detectThreshold);
    if (error.publicCode != PRYON_LITE_ERROR_OK) {
        XLOGD_ERROR("Failed to set detection treshold");
        return false;
    }
        
    m_isShuttingDown = false;

    microphone_set_kwd_params(&m_engine);

    return true;
}

void PryonKeywordDetector::resultCallback(PryonLiteV2Handle* handle, const PryonLiteV2Event* event) {
    XLOGD_DEBUG("resultCallback()");
    if (event->vadEvent != NULL) {
        VadCallback(handle, event->vadEvent);
    }
    if (event->wwEvent != NULL) {
        DetectionCallback(handle, event->wwEvent);
    }
}


/* static */ void PryonKeywordDetector::DetectionCallback(PryonLiteV2Handle* handle, const PryonLiteWakewordResult* result)
{
    XLOGD_DEBUG("DetectionCallback()");

    if (!result) {
        XLOGD_ERROR("Result is nullptr");
        return;
    }

    const PryonKeywordDetector* pryonKWD = reinterpret_cast<PryonKeywordDetector*>(result->userData);
    if (!pryonKWD) {
        XLOGD_ERROR("User data is nullptr");
        return;
    }

    auto sampleLen = pryonKWD->m_streamReader->tell() - result->beginSampleIndex;
    XLOGD_DEBUG("Detection Callback Results:\n"
                 "confidenence = %d, beginSampleIndex = %d, endSampleIndex = %d, m_streamReader->tell() = %d, sampleLen = %d, keyword = %s",
        result->confidence, result->beginSampleIndex, result->endSampleIndex, pryonKWD->m_streamReader->tell(), sampleLen, result->keyword);

    pryonKWD->initiate_mictap();

}

/* static */ void PryonKeywordDetector::VadCallback(PryonLiteV2Handle* handle, const PryonLiteVadEvent* vadEvent)
{
    XLOGD_DEBUG("VadCallback()");
}
    
void PryonKeywordDetector::initiate_mictap(){
    microphone_initiate_tap();
}
    
