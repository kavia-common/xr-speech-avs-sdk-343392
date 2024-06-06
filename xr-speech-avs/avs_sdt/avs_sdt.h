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
#ifndef __AVS_SDT_SUPPORT__
#define __AVS_SDT_SUPPORT__

#include <stdint.h>
#include <stdbool.h>
#include <xrsr.h>
#include <xr_timestamp.h>
#include <jansson.h>
#include <vmic_sdt.h>

#define WEAK_ALIAS(old, new) extern __typeof(old) new __attribute__((weak, alias(#old)))

typedef vmic_sdt_params_t avs_sdt_params_t;
typedef vmic_sdt_stream_params_t avs_sdt_stream_params_t;
typedef vmic_sdt_object_t avs_sdt_object_t;
typedef vmic_sdt_handlers_t avs_sdt_handlers_t;

#ifdef __cplusplus
extern "C" {
#endif

avs_sdt_object_t avs_sdt_create(const avs_sdt_params_t *params);
bool avs_sdt_handlers(avs_sdt_object_t object, const avs_sdt_handlers_t *handlers_in, xrsr_handlers_t *handlers_out);
void avs_sdt_destroy(avs_sdt_object_t object);
void avs_server_msg(const char *message, unsigned long length);
bool avs_sdt_update_mask_pii(avs_sdt_object_t object, bool enable);
bool avs_sdt_send_msg(const char *msg);

#ifdef __cplusplus
}
#endif

#endif

