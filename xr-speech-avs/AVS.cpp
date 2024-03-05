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

#include <cstdlib>
#include <cstdint>
#include <sys/types.h>
#include <sqlite3.h>
#include <thread>

#include <curl/curl.h>
#include <rapidjson/document.h>
#include <rapidjson/istreamwrapper.h>
#include <rapidjson/stringbuffer.h>
#include <rapidjson/filereadstream.h>
#include <VoiceToApps/VideoSkillJsonUtils.h>
#include <IPCServerSampleApp/SampleApplicationReturnCodes.h>
#if defined(ENABLE_SMART_SCREEN_SUPPORT)
#include "SmartScreen/SmartScreen.h"
#endif

#include "AVS.h"
#include "AVS_common.h"
#include "nopoll_listener.h"

#if defined(KWD_PRYON)
 #include "MicHandler.h"
#endif
#define AVS_EVENT_ENDPOINT_PATH "/v3/events"
#define AVS_HTTP_AUTH_HEADER "Authorization: Bearer "
#define AVS_HTTP_TYPE_HEADER "Content-Type: application/json"

#define GATEWAY_SQL_QRY_CMD "SELECT * FROM avsGatewayManager_verificationState;"
#define LOCALE_SQL_QRY_CMD "SELECT * FROM 'deviceSettings' Where Key = 'System.locales'"
#define TIMEZONE_SQL_QRY_CMD "SELECT * FROM 'deviceSettings' Where Key = 'System::timeZone'"

std::string AvsGatewayURL("https://api.amazonalexa.com");
std::string DefaultLocale;
std::string DefaultTimeZone;
SmartScreen *AvsSmartScreen;


bool handle_device_settings(const rapidjson::Value& jsonNode);
#if defined(KWD_PRYON)
void AVSPCMReadFun(void);
std::thread m_pcmreadThread;
#endif

char* getClientConfigValue(char* key_field, char* member_name)
{
    using namespace rapidjson;
    static std::string avsDB("");
    avsDB.clear();
    std::string alexaClientConfig = ALEXA_CLIENT_CONFIG;
    std::string alexaClientModConfig = ALEXA_CLIENT_MOD_CONFIG;
    if (alexaClientModConfig.empty() != true) {
        if((alexaClientModConfig.compare(alexaClientConfig) != 0) && (access(ALEXA_CLIENT_MOD_CONFIG, F_OK) == 0) ){
            alexaClientConfig = ALEXA_CLIENT_MOD_CONFIG;
        }
    }
    XLOGD_DEBUG("Parsing '%s' for %s db path\n", key_field, alexaClientConfig.c_str());
    std::ifstream ifs (alexaClientConfig.c_str(), std::ifstream::in);

    if (ifs.is_open()) {
        IStreamWrapper isw { ifs };
        Document doc {};
        doc.ParseStream(isw);

        if (!doc.HasParseError() && doc.IsObject()
                && doc.HasMember(key_field) && doc[key_field].IsObject()
                && doc[key_field].GetObject().HasMember(member_name)) {
            const Value& Database = doc[key_field];
            if(Database[member_name].IsString()){
                avsDB = Database[member_name].GetString();
            }
            else if((Database[member_name].IsObject()) || (Database[member_name].IsArray())){
                StringBuffer stringBuffer;
                Writer<StringBuffer> writer(stringBuffer);
                if (Database[member_name].Accept(writer)) {
                    avsDB = stringBuffer.GetString();
                }
            }
            else if (Database[member_name].IsInt64()) {
                avsDB = std::to_string(Database[member_name].GetInt64());
            }
            else if (Database[member_name].IsBool()) {
                avsDB = (Database[member_name].GetBool()==true)?"true":"false";
            }
            else {
                XLOGD_ERROR(" ERR, reason=invalidType");
            }
            XLOGD_DEBUG("Got member %s value as '%s'\n", member_name, avsDB.c_str());
        }
    }
    return (char*)avsDB.c_str();
}

void AVSIPCAppThreadFun(void)
{
    if(AvsSmartScreen)
    {
        AvsSmartScreen->Initialize();
        //AvsSmartScreen.reset();
    }
}

#if defined(KWD_PRYON)
void AVSPCMReadFun(void)
{
    while(true){
        microphone_read();
    }
}
#endif

void AVS_Initialize()
{
    if (AvsSmartScreen == NULL) {
        AvsSmartScreen = new SmartScreen();
        if (AvsSmartScreen == NULL) {
            XLOGD_ERROR("AVS_Initialize SmartScreen object re-create failed.");
            // TODO: clean up trigger ?
        } else {
            AvsSmartScreen->AVSAppThread = std::thread(AVSIPCAppThreadFun);
            #if defined(KWD_PRYON)
                m_pcmreadThread = std::thread(AVSPCMReadFun);
            #endif
        }
    }
    XLOGD_INFO("Using AVS_MISC_DB_PATH as '%s'\n", getClientConfigValue("miscDatabase", "databaseFilePath"));
    qry_sql_db(getClientConfigValue("miscDatabase", "databaseFilePath"),GATEWAY_SQL_QRY_CMD,"gateway_url_qry");
}

void AVS_DeInitialize()
{
    if (AvsSmartScreen) {
        if (!AvsSmartScreen->Deinitialize()) {
            XLOGD_ERROR("AvsSmartScreen->Deinitialize() failed.");
        }

        if (AvsSmartScreen->AVSAppThread.joinable()) {
            XLOGD_DEBUG("AVSAppThread.joinable(), joining...");
            AvsSmartScreen->AVSAppThread.join();
        }
        #if defined(KWD_PRYON)
            if(m_pcmreadThread.joinable()) {
                m_pcmreadThread.join();
            }
        #endif
        
        delete AvsSmartScreen;
    }
}

void Voice_Start()
{
    #if !defined(KWD_PRYON)
    if (AvsSmartScreen) {
        AvsSmartScreen->Start();
    }
    #endif
}

void Voice_Stop()
{
    #if !defined(KWD_PRYON)
    if (AvsSmartScreen) {
        AvsSmartScreen->Stop();
    }
    #endif
}


void Voice_Data(const uint32_t seq, const uint8_t dataBuffer[], const uint16_t length)
{
    #if !defined(KWD_PRYON)
    if (AvsSmartScreen) {
        AvsSmartScreen->Data(seq, dataBuffer, length);
    }
    #endif
}


void set_avs_gateway(const char *GatewayURL)
{
    rapidjson::Document doc;
    std::string payload = GatewayURL;
    rapidjson::Value::ConstMemberIterator Directive_It;
    rapidjson::Value::ConstMemberIterator Payload_It;

    if (parseJSONString(payload, &doc) == true) {
        // extract directive
        if (!findJSONNode(doc, "directive", &Directive_It)) {
            XLOGD_ERROR("parse msgPayload ERR: reason=DirectiveTagMissing\n");
            return;
        }
        // extract payload
        if (!findJSONNode(Directive_It->value, "payload", &Payload_It)) {
            XLOGD_ERROR("parse msgPayload ERR: reason=payloadTagMissing\n");
            return;
        }
        // extract gateway
        if (!retrieveValue(Payload_It->value, "gateway", &AvsGatewayURL)) {
            XLOGD_ERROR("parse msgPayload ERR: reason=GatewayTagMissing\n");
            return;
        }
    }
    XLOGD_DEBUG("Gateway URL updated %s\n", AvsGatewayURL.c_str());
}

static int SqlReadCallback(void* data, int argc, char** argv, char** azColName)
{
    rapidjson::Document doc;
    std::string value;

    XLOGD_DEBUG("SQL Read Callback data %s !\n",(char*)data);

    if (argc > 1) {
        if (argv[1] != NULL) {
            if(strcmp((char*)data, "gateway_url_qry") == 0){
                value = argv[1];
                if (parseJSONString(value, &doc) == true) {
                    retrieveValue(doc, "gatewayURL", &AvsGatewayURL);
                    XLOGD_INFO("Gateway URL..!!! %s\n", AvsGatewayURL.c_str());
                }
            }
            else if(strcmp((char*)data, "locale_qry") == 0){
                DefaultLocale.clear();
                DefaultLocale = argv[1];
                XLOGD_INFO("Default locale..!!! %s\n", DefaultLocale.c_str());
            }
            else if(strcmp((char*)data, "timezone_qry") == 0){
                DefaultTimeZone.clear();
                DefaultTimeZone = argv[1];
                XLOGD_INFO("Default time zone..!!! %s\n", DefaultTimeZone.c_str());
            }
        }
    }
    return 0;
}

int qry_sql_db(char* DBpath, char* sql_cmd, char* clbck_data)
{
    sqlite3* DB = nullptr;
    int ret = 0;
    XLOGD_DEBUG("\n db path %s, sql cmd %s, dta %s !\n",DBpath,sql_cmd,clbck_data);
    ret = sqlite3_open(DBpath, &DB);
    if (!ret) {
        XLOGD_DEBUG("Opened Database Successfully!\n");
        int rc = sqlite3_exec(DB, sql_cmd, SqlReadCallback, (void*)clbck_data, NULL);
        if (rc != SQLITE_OK) {
            XLOGD_ERROR("Error SELECT\n");
            ret = 0;
        } else {
            XLOGD_DEBUG("Operation OK!\n");
        }
        sqlite3_close(DB);
    } else {
        XLOGD_ERROR("Error open DB: %s\n",sqlite3_errmsg(DB));
    }

    return (((ret != 0)?0:-1));
}

bool Voice_send_msg_to_server(const char *msg)
{
    rapidjson::Document doc;
    std::string payload = msg;
    std::string EventEndpoint = AvsGatewayURL;
    std::string curlData = "";
    std::string BearerToken = "";
    std::string AuthHeader = AVS_HTTP_AUTH_HEADER;
    std::string EventData = "";
    std::string NameSpaceData = "";
    rapidjson::Value::ConstMemberIterator Payload_It;
    rapidjson::Value::ConstMemberIterator Event_It;
    rapidjson::Value::ConstMemberIterator Header_It;


    EventEndpoint.append(AVS_EVENT_ENDPOINT_PATH);
    if (parseJSONString(payload, &doc) == true) {
        if (!retrieveValue(doc, "msgPayload", &curlData)) {
            XLOGD_ERROR("parse msgPayload ERR: reason=msgPayloadTagMissing\n");
            return false;
        }
        // extract msg payload
        if (!findJSONNode(doc, "msgPayload", &Payload_It)) {
            XLOGD_ERROR("parse msgPayload ERR: reason=payloadTagMissing\n");
            return false;
        }
        if (retrieveValue(Payload_It->value, "DeviceSettings", &EventData)) {
            XLOGD_DEBUG("AVS DEVICE SETTINGS....!!!\n");
            return handle_device_settings(Payload_It->value);
        }

        // extract event
        else if (!retrieveValue(Payload_It->value, "event", &EventData)) {
            XLOGD_ERROR("parse msgPayload ERR: reason=EventTagMissing\n");
            return false;
        }
        if(strcmp(EventData.c_str(),"ResetAVS") == 0){
           XLOGD_INFO("AVS Reset Login....!!!\n");

           if (AvsSmartScreen) {
              AvsSmartScreen->ResetLogin();
           }
           return true;
        }
        if(strcmp(EventData.c_str(),"DismissAlert") == 0){
           XLOGD_INFO("Dismiss Active Alert....!!!\n");

           if (AvsSmartScreen) {
              AvsSmartScreen->DismissActiveAlert();
           }
           return true;
        }
        if(strcmp(EventData.c_str(),"Skip Alexa Login") == 0){
           XLOGD_INFO("AVS skip Login....!!!\n");

           std::string param = "{\"state_reporter\":\"login\",\"state\":\"User request to disable Alexa\"}";
           avs_server_msg(param.c_str(), (unsigned long)param.length());

           return true;
        }
        if(Payload_It->value.HasMember("event") && Payload_It->value["event"].IsObject()){
            XLOGD_INFO("Process event object....!!!\n");
            // check for volumechange event
            if (!findJSONNode(Payload_It->value, "event", &Event_It)) {
                XLOGD_ERROR("parse Header ERR: reason=HeaderTagMissing\n");
                return false;
            }

            if (!findJSONNode(Event_It->value, "header", &Header_It)) {
                XLOGD_ERROR("parse Header ERR: reason=HeaderTagMissing\n");
                return false;
            }

            if (!retrieveValue(Header_It->value, "namespace", &NameSpaceData)) {
                XLOGD_ERROR("parse Namespace ERR: reason=NamespaceTagMissing\n");
                return false;
            }
            
            if((strcmp(NameSpaceData.c_str(),"Alexa.ApplicationStateReporter") == 0) || (strcmp(NameSpaceData.c_str(),"Alexa.PlaybackStateReporter") == 0) || (strcmp(NameSpaceData.c_str(),"Alexa.PowerController") == 0)){
               XLOGD_INFO("Change Application state report....!!!\n");
               std::string EvtName = "";
               std::string EvtValue = "";
               
                if (!retrieveValue(Header_It->value, "name", &EvtName)) {
                    XLOGD_ERROR("parse Namespace ERR: reason=NamespaceTagMissing\n");
                    return false;
                }
                if (!retrieveValue(Header_It->value, "value", &EvtValue)) {
                    XLOGD_ERROR("parse Namespace ERR: reason=NamespaceTagMissing\n");
                    return false;
                }
                if (AvsSmartScreen) {
                    AvsSmartScreen->ChangeReport(NameSpaceData,EvtName,EvtValue);
                }
                return true;
               
            }
            
            if(strcmp(NameSpaceData.c_str(),"Speaker") == 0){
               XLOGD_INFO("Change speaker setting....!!!\n");

                int64_t volume = 0;
                bool mute;
                bool setMute = false;
                rapidjson::Value::ConstMemberIterator EventPayload_It;
                rapidjson::Value::ConstMemberIterator Volume_It;
                rapidjson::Value::ConstMemberIterator Mute_It;

                if (!findJSONNode(Event_It->value, "payload", &EventPayload_It)) {
                    XLOGD_ERROR("parse payload ERR: reason=PayloadTagMissing\n");
                    return false;
                }

                if (findJSONNode(EventPayload_It->value, "volume", &Volume_It)) {

                    if (Volume_It->value.IsInt64()) {
                        volume = Volume_It->value.GetInt64();
                    }
                    else{
                        return false;
                    }
                }
                else{
                    setMute = true;
                }

                if (!findJSONNode(EventPayload_It->value, "muted", &Mute_It)) {
                    XLOGD_ERROR("parse Muted ERR: reason=MutedTagMissing\n");
                    return false;
                }

                if (Mute_It->value.IsBool()) {
                    mute = Mute_It->value.GetBool();
                }
                else{
                    return false;
                }

                if (AvsSmartScreen) {
                    AvsSmartScreen->ChangeVolume((int8_t)volume,setMute,mute);
                }
                return true;
            }
        }
        else{
            XLOGD_ERROR("event object not found....!!!\n");
            return false;
        }

        if (AvsSmartScreen) {
            BearerToken = AvsSmartScreen->GetBearerToken();
            AuthHeader.append(BearerToken);
            XLOGD_DEBUG("Auth token ....!!!%s\n", AuthHeader.c_str());
        }
        else
        {
            return false;
        }
    } else {
        return false;
    }
    if (!(curlData.empty())) {
        CURL * curl = NULL;
        CURLcode res;
        struct curl_slist * headers = NULL;
        curl = curl_easy_init();
        if (curl == NULL){
            XLOGD_ERROR("curl init failed\n");
            return false;
        }
        headers = curl_slist_append(headers, AuthHeader.c_str());
        headers = curl_slist_append(headers, AVS_HTTP_TYPE_HEADER);
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
        curl_easy_setopt(curl, CURLOPT_URL, EventEndpoint.c_str());
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, curlData.c_str());
        res = curl_easy_perform(curl);
        // Check for errors
        if (res != CURLE_OK){
            XLOGD_ERROR("curl_easy_perform() failed: %s\n", curl_easy_strerror(res));
            curl_easy_cleanup(curl);
            return false;
        } else {
            long response_code = CURLE_OK;
            curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &response_code);
            XLOGD_DEBUG("Event sent to the endpoint, response received id: %ld\n", response_code);
        }
        curl_easy_cleanup(curl);
    } else {
        return false;
    }
    return true;
}

bool handle_device_settings(const rapidjson::Value& jsonNode)
{

    std::string DS_Value;
    if (!retrieveValue(jsonNode, "DeviceSettings", &DS_Value)) {
        XLOGD_ERROR("parse Payload ERR: reason=PayloadTagMissing\n");
        return false;
    }

    if(strcmp(DS_Value.c_str(),"Get Device Settings") == 0){
        XLOGD_INFO("Get Device setting....!!!\n");
        qry_sql_db(getClientConfigValue("deviceSettings", "databaseFilePath"),(char*)LOCALE_SQL_QRY_CMD,(char*)"locale_qry");
        qry_sql_db(getClientConfigValue("deviceSettings", "databaseFilePath"),(char*)TIMEZONE_SQL_QRY_CMD,(char*)"timezone_qry");

        std::string param;
        param.append("{\"deviceSettings\":{\"currentLocale\":");
        param.append(DefaultLocale);
        param.append(",\"currentTimezone\":");
        param.append(DefaultTimeZone);
        param.append(",\"supportedLocales\":");
        param.append(getClientConfigValue("deviceSettings", "locales"));
        param.append(",\"supportedLocaleCombinations\":");
        param.append(getClientConfigValue("deviceSettings", "localeCombinations"));
        param.append("}}");
        avs_server_msg(param.c_str(), (unsigned long)param.length());
    }
    else if(strcmp(DS_Value.c_str(),"Set Device Settings") == 0){
        XLOGD_INFO("Set Device setting....!!!\n");
        rapidjson::Value::ConstMemberIterator Value_It;
        rapidjson::Value::ConstMemberIterator Locale_It;
        std::vector<std::string> locale_value;
        std::string timezone_value;

        if (!findJSONNode(jsonNode, "values", &Value_It)) {
            XLOGD_ERROR("parse values ERR: reason=ValuesTagMissing\n");
            return false;
        }

        if (findJSONNode(Value_It->value, "locale", &Locale_It)) {
            if(Locale_It->value.IsArray()){
                for (auto& val : Locale_It->value.GetArray()){
                    if(val.IsString()){
                        locale_value.emplace_back(val.GetString());
                    }
                }
                if (AvsSmartScreen) {
                    AvsSmartScreen->ChangeDeviceSettings("locale",&locale_value);
                }
            }
        }
        else if (retrieveValue(Value_It->value, "timezone", &timezone_value)) {
            if (AvsSmartScreen) {
                AvsSmartScreen->ChangeDeviceSettings("timezone",&timezone_value);
            }
        }
        else
        {
            XLOGD_ERROR("Invalid settings param....!!!\n");
            return false;
        }

    }
    else{
        XLOGD_ERROR("Invalid Device Settings....!!!\n");
        return false;
    }

    return true;

}

void avs_server_msg(const char *message, unsigned long length)
{
    char json_msg[length+30];
    bzero(json_msg,sizeof(json_msg));
    snprintf(json_msg, sizeof(json_msg), "{\"xr_speech_avs\":%s}", message);

    if(!(no_poll_send_msg(json_msg,(unsigned long)strlen(json_msg))))
    {
        XLOGD_ERROR("send server msg failed\n");
    }

}

