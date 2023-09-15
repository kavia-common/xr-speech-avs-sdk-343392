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
 */

/*
 * This is just a reference implementation based on AVS documentation.
 * TODOs: change popen with library calls, derive SO_PIN based on Account ID.
 */

#include <iostream>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <dlfcn.h>
#include <filesystem>
#include <rapidjson/document.h>
#include <rapidjson/istreamwrapper.h>
#include <rapidjson/stringbuffer.h>
#include <rapidjson/filereadstream.h>
#include <rapidjson/filewritestream.h>
#include <rapidjson/writer.h>
#include <rapidjson/prettywriter.h>

#include <sys/stat.h>

#ifdef ACSDK_USE_RFC
#include <rfcapi.h>
#endif
#ifdef ACSDK_USE_IARMBUS
#include <mfrMgr.h>
#include <libIBus.h>
#endif
#ifdef RDK_BUILD
#include <rdkx_logger.h>
#else /* !RDK_BUILD */
#define XLOGD_INFO(fmt, args...)    fprintf(stdout, fmt, ##args)
#define XLOGD_DEBUG(fmt, args...)   fprintf(stdout, fmt, ##args)
#define XLOGD_ERROR(fmt, args...)   fprintf(stdout, fmt, ##args)
#endif

#ifndef ACSDK_SOFTHSM_WORKDIR
#error "ACSDK_SOFTHSM_WORKDIR is undefined."
#else
#pragma message ACSDK_SOFTHSM_WORKDIR
#endif
#ifndef ALEXA_CLIENT_CONFIG
#error "ALEXA_CLIENT_CONFIG is undefined."
#else
#pragma message ALEXA_CLIENT_CONFIG
#endif



bool iarm_init(void) {
   IARM_Result_t result;
   // Initialize the IARM Bus
   result = IARM_Bus_Init("avsSoftHSMKeyCreator");
   if(IARM_RESULT_SUCCESS != result) {
      XLOGD_ERROR(" Unable to initialize IARM bus!\n");
      return(false);
   }
   // Connect to IARM Bus
   result = IARM_Bus_Connect();
   if(IARM_RESULT_SUCCESS != result) {
      XLOGD_ERROR(" Unable to connect IARM bus!\n");
      return(false);
   }
   return(true);
}

bool GetMFRSerialData(std::string& response)
{
    bool result = false;
#ifdef ACSDK_USE_IARMBUS
    if(!iarm_init()){
        return result;
    }
    IARM_Bus_MFRLib_GetSerializedData_Param_t param;
    param.bufLen = 0;
    param.type = mfrSERIALIZED_TYPE_SERIALNUMBER;
    auto status = IARM_Bus_Call(
        IARM_BUS_MFRLIB_NAME, IARM_BUS_MFRLIB_API_GetSerializedData, &param, sizeof(param));
    if ((status == IARM_RESULT_SUCCESS) && param.bufLen) {
        response.assign(param.buffer, param.bufLen);
        XLOGD_INFO("Get IARM_BUS_MFRLIB_API_GetSerializedData: '%s'\n", response.c_str());
        result = true;
    } else {
        XLOGD_INFO("MFR error [%d]", status);
    }
#endif
    return result;
}

std::string getDeviceSerialNumber(void)
{
    std::string serialNumber("ERROR");
    if(!GetMFRSerialData(serialNumber)){
    #ifdef ACSDK_USE_RFC
        RFC_ParamData_t param;
        auto status = getRFCParameter(nullptr, "Device.DeviceInfo.SerialNumber", &param);
        if ((status == WDMP_SUCCESS) && param.value[0]) {
            serialNumber = param.value;
            XLOGD_INFO("getRFCParameter Device.DeviceInfo.SerialNumber: '%s'\n", serialNumber.c_str());
        }
    #endif
    }

    return serialNumber;
}

bool setDeviceSerialNumber(std::string SerialNumber)
{
    using namespace rapidjson;
    Document doc {};
    //open input file
    std::ifstream ifs (ALEXA_CLIENT_CONFIG, std::ifstream::in);
    if (ifs.is_open()) {
        IStreamWrapper isw { ifs };
  
        doc.ParseStream(isw);
        if (doc.HasParseError() || !doc.HasMember("deviceInfo") || !doc["deviceInfo"].IsObject()
            || !doc["deviceInfo"].GetObject().HasMember("deviceSerialNumber")) {
            XLOGD_ERROR("%s is not matching with required parse logic.\n", ALEXA_CLIENT_CONFIG);
            return false;
        } else if (doc.IsObject() && doc.HasMember("deviceInfo") && doc["deviceInfo"].IsObject()
                && doc["deviceInfo"].GetObject().HasMember("deviceSerialNumber")) {
            Value& diObj = doc["deviceInfo"];
            if (diObj["deviceSerialNumber"].IsString()) {
                Value& dsObj = diObj["deviceSerialNumber"];
                dsObj.SetString(SerialNumber.c_str(), SerialNumber.size(), doc.GetAllocator());
            }
            XLOGD_DEBUG("set member '%s' with value '%s'\n", "deviceSerialNumber", SerialNumber.c_str());
        }
        ifs.close();
    } else {
        XLOGD_ERROR("ifstream error: '%s'\n", ALEXA_CLIENT_CONFIG);
    }
    
    // open output file
    FILE* file = fopen(ALEXA_CLIENT_MOD_CONFIG,"w");
    if (file) {
        struct stat bytes;
        stat(ALEXA_CLIENT_CONFIG,&bytes);// get config file size
        const int fileSize = bytes.st_size + 50;
        char buffer[fileSize];
        bzero(buffer,sizeof(buffer)); // set to zero
        // Write the JSON data to the file
        FileWriteStream os(file, buffer, sizeof(buffer));
        PrettyWriter<FileWriteStream> writer(os);
        doc.Accept(writer);
        fclose(file);
    }
    else{
        XLOGD_ERROR("ofstream error: '%s'\n", ALEXA_CLIENT_MOD_CONFIG);
    }
    
    return true;
    
}

std::string getAlexaClientConfigValue(const char* pkcs11ObjName, const char* pkcs11ObjKeyName)
{
    using namespace rapidjson;
    static std::string pkcs11ObjValue("ERROR");
    XLOGD_INFO("Parsing '%s' for '%s:%s' configurations.\n", ALEXA_CLIENT_CONFIG, pkcs11ObjName, pkcs11ObjKeyName);

    std::ifstream ifs (ALEXA_CLIENT_CONFIG, std::ifstream::in);
    if (ifs.is_open()) {
        IStreamWrapper isw { ifs };
        Document doc {};
        doc.ParseStream(isw);
        if (doc.HasParseError() || !doc.HasMember(pkcs11ObjName) || !doc[pkcs11ObjName].IsObject()
            || !doc[pkcs11ObjName].GetObject().HasMember(pkcs11ObjKeyName)) {
            XLOGD_ERROR("%s is not matching with required parse logic.\n", ALEXA_CLIENT_CONFIG);
            return std::string("ERROR");
        } else if (doc.IsObject() && doc.HasMember(pkcs11ObjName) && doc[pkcs11ObjName].IsObject()
                && doc[pkcs11ObjName].GetObject().HasMember(pkcs11ObjKeyName)) {
            const Value& pkcs11Obj = doc[pkcs11ObjName];
            if (pkcs11Obj[pkcs11ObjKeyName].IsString()) {
                pkcs11ObjValue = pkcs11Obj[pkcs11ObjKeyName].GetString();
            }
            XLOGD_DEBUG("Got member '%s' with value '%s'\n", pkcs11ObjKeyName, pkcs11ObjValue.c_str());
        }
    } else {
        XLOGD_ERROR("ifstream error: '%s'\n", ALEXA_CLIENT_CONFIG);
    }
    return pkcs11ObjValue;
}

int main(int argc, char** argv)
{
    int retVal = 0;
    char buffer[128] = {'\0'};
    std::string data("");

    /* Ensure required binaries are available to proceed. */
    std::string cmd = std::string("which softhsm2-util pkcs11-tool");
    FILE *fptr = popen(cmd.c_str(), "r");
    if (fptr) {
        retVal = 0;
        memset(buffer, 0, sizeof(buffer));
        while (fgets(buffer, sizeof buffer, fptr) != NULL) {
            data = buffer;
            if ((std::string::npos != data.find("softhsm2-util"))||(std::string::npos != data.find("pkcs11-tool"))) retVal++;
            if (feof(fptr)) break;
        }
        pclose(fptr);
        if (2 != retVal) {
            XLOGD_ERROR("Error failed: '%s'\n.", cmd.c_str());
            cmd = std::string("type softhsm2-util pkcs11-tool");
            fptr = popen(cmd.c_str(), "r");
            if (fptr) {
                retVal = 0;
                memset(buffer, 0, sizeof(buffer));
                while (fgets(buffer, sizeof buffer, fptr) != NULL) {
                    data = buffer;
                    if ((std::string::npos != data.find("softhsm2-util"))||(std::string::npos != data.find("pkcs11-tool"))) retVal++;
                    if (feof(fptr)) break;
                }
                pclose(fptr);
            }
            XLOGD_ERROR("Error failed: '%s'\n.", cmd.c_str());
            std::exit(EXIT_FAILURE);
        }
    }

    std::string acsdkPKCS11Module = getAlexaClientConfigValue("pkcs11Module", "libraryPath");
    std::string acsdkPKCS11Token = getAlexaClientConfigValue("pkcs11Module", "tokenName");
    std::string acsdkPKCS11PIN = getAlexaClientConfigValue("pkcs11Module", "userPin");
    std::string acsdkPKCS11MainKey = getAlexaClientConfigValue("pkcs11Module", "defaultKeyName");
    std::string soPIN = getDeviceSerialNumber();

    if ((acsdkPKCS11Module == "ERROR") || (acsdkPKCS11Token == "ERROR")|| (acsdkPKCS11PIN == "ERROR")||
        (acsdkPKCS11MainKey == "ERROR") || (soPIN == "ERROR")) {
        XLOGD_ERROR("Abort; getAlexaClientConfigValue or getDeviceSerialNumber returned ERROR.");
        std::exit(EXIT_FAILURE);
    }

    XLOGD_DEBUG("Variables are:'%s', '%s', '%s'\n", acsdkPKCS11MainKey.c_str(), acsdkPKCS11Token.c_str(), acsdkPKCS11PIN.c_str());
    XLOGD_DEBUG("Variables are:'%s', '%s', '%s'\n", soPIN.c_str(), acsdkPKCS11Module.c_str(), ACSDK_SOFTHSM_WORKDIR);
    
    /* check if device serial number is different in conif file */
    if(soPIN.compare(getAlexaClientConfigValue("deviceInfo", "deviceSerialNumber")) != 0){
        setDeviceSerialNumber(soPIN);
    }

    /* Check if HSM toekn with our label exists and exit if success. */
    cmd = std::string("export SOFTHSM2_CONF=") + ACSDK_SOFTHSM_WORKDIR + "/.softhsm2/softhsm2.conf;pkcs11-tool --module " + acsdkPKCS11Module + " -t --label " + acsdkPKCS11MainKey;
    fptr = popen(cmd.c_str(), "r");
    if (fptr) {
        retVal = 0;
        memset(buffer, 0, sizeof(buffer));
        while (fgets(buffer, sizeof buffer, fptr) != NULL) {
            data = buffer;
            if (std::string::npos != data.find("No errors")) retVal++;
            if (feof(fptr)) break;
        }
        pclose(fptr);
        if (retVal) {
            XLOGD_ERROR("Healthy key detected; exiting to reuse.\n");
            std::exit(EXIT_SUCCESS);
        }
    }

    /* Could be corrupted; delete and re-create. */
    if (!retVal) {
        if (std::filesystem::remove_all(std::string(ACSDK_SOFTHSM_WORKDIR)+"/.softhsm2"))
            XLOGD_DEBUG("remove_all for '%s/.softhsm2' failed.", ACSDK_SOFTHSM_WORKDIR);
        if (!std::filesystem::create_directories(std::string(ACSDK_SOFTHSM_WORKDIR)+"/.softhsm2/tokens"))
            XLOGD_DEBUG("create_directories for '%s/.softhsm2/tokens' failed.", ACSDK_SOFTHSM_WORKDIR);
        /* Create SoftHSM configuration file. */
        cmd = std::string(ACSDK_SOFTHSM_WORKDIR) +"/.softhsm2/softhsm2.conf";
        std::ofstream ostrm(cmd, std::ios::trunc);
        ostrm << "directories.tokendir = " << ACSDK_SOFTHSM_WORKDIR << "/.softhsm2/tokens" << std::endl << "objectstore.backend = file" << std::endl;
    }

    /* Check if PKCS11 Token slot exists; else create. */
    cmd = std::string("export SOFTHSM2_CONF=") + ACSDK_SOFTHSM_WORKDIR + "/.softhsm2/softhsm2.conf;softhsm2-util --show-slots";
    fptr = popen(cmd.c_str(), "r");
    if (fptr) {
        retVal = 0;
        memset(buffer, 0, sizeof(buffer));
        while (fgets(buffer, sizeof buffer, fptr) != NULL) {
            data = buffer;
            if (std::string::npos != data.find(acsdkPKCS11Token)) retVal++;
            if (feof(fptr)) break;
        }
        pclose(fptr);
        if (!retVal) {
            /* Create PKCS11 Token */
            cmd = std::string("export SOFTHSM2_CONF=") + ACSDK_SOFTHSM_WORKDIR + "/.softhsm2/softhsm2.conf;softhsm2-util --init-token ";
            cmd += std::string("--free --label ") + acsdkPKCS11Token +" --pin " + acsdkPKCS11PIN + " --so-pin " + soPIN;
            fptr = popen(cmd.c_str(), "r");
            if (fptr) {
                retVal = 0;
                memset(buffer, 0, sizeof(buffer));
                while (fgets(buffer, sizeof buffer, fptr) != NULL) {
                    data = buffer;
                    if (std::string::npos != data.find("The token has been initialized")) retVal++;
                    if (feof(fptr)) break;
                }
                pclose(fptr);
                if (!retVal) { std::exit(EXIT_FAILURE); }
            }
        }
    }

    /* Create HSM secret. */
    cmd = std::string("export SOFTHSM2_CONF=") + ACSDK_SOFTHSM_WORKDIR + "/.softhsm2/softhsm2.conf;pkcs11-tool --module " + acsdkPKCS11Module + " --pin " + acsdkPKCS11PIN;
    cmd += std::string(" --token-label ") + acsdkPKCS11Token + " --keygen --key-type aes:32 --private --sensitive --label " + acsdkPKCS11MainKey;
    fptr = popen(cmd.c_str(), "r");
    if (fptr) {
        retVal = 0;
        memset(buffer, 0, sizeof(buffer));
        while (fgets(buffer, sizeof buffer, fptr) != NULL) {
            data = buffer;
            if (std::string::npos != data.find(acsdkPKCS11MainKey)) retVal++;
            if (feof(fptr)) break;
        }
        pclose(fptr);
        if (!retVal) { std::exit(EXIT_FAILURE); }
    }

    /* Verify HSM secret. */
    cmd = std::string("export SOFTHSM2_CONF=") + ACSDK_SOFTHSM_WORKDIR + "/.softhsm2/softhsm2.conf;pkcs11-tool --module " + acsdkPKCS11Module + " --login --pin " + acsdkPKCS11PIN;
    cmd += std::string(" --token-label ") + acsdkPKCS11Token + " -LO";
    fptr = popen(cmd.c_str(), "r");
    if (fptr) {
        retVal = 0;
        memset(buffer, 0, sizeof(buffer));
        while (fgets(buffer, sizeof buffer, fptr) != NULL) {
            data = buffer;
            if ((std::string::npos != data.find(acsdkPKCS11MainKey))||(std::string::npos != data.find(acsdkPKCS11Token))) retVal++;
            if (feof(fptr)) break;
        }
        pclose(fptr);
        if (2 != retVal) { std::exit(EXIT_FAILURE); }
    }
    XLOGD_ERROR("Required HSM keys created.\n");
    return 0;
}
