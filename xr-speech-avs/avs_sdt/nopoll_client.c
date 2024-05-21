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
 */
 
#include <rdkx_logger.h>
#include <openssl/err.h>

#include <string.h>
#include <stdint.h>
#include <sys/types.h>
#include <stdbool.h>
#include <pthread.h>
//#include "AVS.h"
#include "avs_sdt.h"
#include "nopoll_client.h"

pthread_t thread_id;

//int connection_close_count = 0;
noPollConn *client = NULL;
noPollCtx *ctx = NULL;
noPollMsg * previous_msg = NULL;

void *nopollThreadFun(void *vargp)
{
    if(!Check_Connection_Status())
    {
        XLOGD_INFO("Re-trigger connection with server....");
        while(!retrigger_connection())
        {
            XLOGD_ERROR("Connection retrigger failed....");
            sleep(5);
        }
        
        XLOGD_INFO("Re-trigger sucess...!!!!");
        
    }
    else if (! nopoll_conn_set_sock_block (nopoll_conn_socket (client), nopoll_false)) {
        XLOGD_ERROR("ERROR: failed to configure non-blocking state to connection..\n");
    }

    /* process events */
    nopoll_loop_wait (ctx, 0);
}

void listener_on_message (noPollCtx * ctx, noPollConn * conn, noPollMsg * msg, noPollPtr user_data)
{
   XLOGD_DEBUG("listener_on_message callback called...\n");
   bool text = false;
   bool invalid = false;
   static bool expecting_fragment_frame = false;
   noPollMsg  * aux;
   
   if(!expecting_fragment_frame){
    noPollOpCode opcode = nopoll_msg_opcode(msg);
    switch(opcode) {
      case NOPOLL_TEXT_FRAME: {
         XLOGD_DEBUG("Received Text Frame...\n");
         text = true;
         break;
      }
      case NOPOLL_BINARY_FRAME: {
         XLOGD_DEBUG("Received Text Binary...\n");
         break;
      }
      default: {
         XLOGD_DEBUG("Received Invalid format..\n");
         invalid = true;
         break;
      }
    }
   }
    if(invalid)
    {
      return;
    }

    if (nopoll_msg_is_fragment (msg)) {
        /* call to join this message */
        aux          = previous_msg;
        previous_msg = nopoll_msg_join (previous_msg, msg);
        nopoll_msg_unref (aux);
        if (! nopoll_msg_is_final (msg)) {
            expecting_fragment_frame = true;
            XLOGD_DEBUG("Fargment of frame received..\n");
            return;
        } /* end if */
        expecting_fragment_frame = false;
        XLOGD_DEBUG("Found final fragment........!!! size = %d: \n",nopoll_msg_get_payload_size(previous_msg));
        if(text){
            process_text_msg((const char *)nopoll_msg_get_payload(previous_msg),nopoll_msg_get_payload_size(previous_msg));
        }
        /* release reference */
        nopoll_msg_unref (previous_msg);
        previous_msg = NULL;

        return;
    }

    if(text){
            process_text_msg((const char *)nopoll_msg_get_payload(msg),nopoll_msg_get_payload_size(msg));
    }
    
    nopoll_msg_unref(msg);
    return;
    
}

void process_text_msg(const char *msg, int lenght)
{
    
    if (strstr(msg, "xr_speech_avs")) {        
        avs_server_msg(msg, (unsigned long)lenght);
    }
}

bool no_poll_send_text_msg(char *message, unsigned long length)
{
    unsigned long bytes_sent = nopoll_conn_send_text (client, message, length);
    XLOGD_DEBUG("no_poll_send_msg: bytes_sent %ld , lenght %ld .....message %s...\n", bytes_sent, length, message);
    if ( bytes_sent != length) {
        return false;
    } 
    return true;
    
}

bool no_poll_send_bin_msg(const uint8_t *message, unsigned long length)
{
    unsigned long bytes_sent = nopoll_conn_send_binary (client, (const char *)message, length);
    XLOGD_DEBUG("no_poll_send_bin: bytes_sent %ld , lenght %ld ...\n", bytes_sent, length);
    if ( bytes_sent != length) {
        return false;
    } 
    return true;
    
}

bool Initialize_Client(void)
{

    XLOGD_DEBUG("Initialize websocket client...");
    //XLOGD_DEBUG(SDT_WS_PORT);
    /* create the context */
    ctx = nopoll_ctx_new ();
    if(ctx == NULL){
        XLOGD_ERROR("ERROR: Context creation failed ");
        return false;
    }
    /* call to create a client */
    client = nopoll_conn_new (ctx, NP_SERVER_ADDR, SDT_WS_PORT, NULL, NULL, NULL, NULL);

    /* set on message received */
    nopoll_ctx_set_on_msg (ctx, listener_on_message, NULL);
        
    /* process events */
    //nopoll_loop_wait (ctx, 0);
    pthread_create(&thread_id, NULL, nopollThreadFun, NULL);

    return true;
}

bool Check_Connection_Status(void)
{
    if ( nopoll_conn_is_ok (client)) {
        return true;
    }
    else
    {
        return false;
    }
}

bool retrigger_connection(void)
{
    XLOGD_DEBUG("Retrigger the client connection with server....");
    /* close the connection */
    nopoll_conn_close (client);
    client = nopoll_conn_new (ctx, NP_SERVER_ADDR, SDT_WS_PORT, NULL, NULL, NULL, NULL);
    if (! nopoll_conn_is_ok (client)) {
        return false;
    }
    
    if (! nopoll_conn_set_sock_block (nopoll_conn_socket (client), nopoll_false)) {
        XLOGD_ERROR("ERROR: failed to configure non-blocking state to connection..\n");
        return false;
    } 
        
    return true;
    
}

void Deinitialize_client(void)
{
    /* unref connection */
    nopoll_conn_close (client);
        /* finish */
    if (previous_msg) {
        nopoll_msg_unref (previous_msg);
    } /* end if */

    nopoll_ctx_unref (ctx);

    /* call to release all pending memory allocated as a
     * consequence of using nopoll (especially TLS) */
    nopoll_cleanup_library ();
    
    return;
}
