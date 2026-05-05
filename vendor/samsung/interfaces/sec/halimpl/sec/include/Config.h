/******************************************************************************
 *
 *  Copyright (C) 1999-2012 Broadcom Corporation
 *
 *  Licensed under the Apache License, Version 2.0 (the "License");
 *  you may not use this file except in compliance with the License.
 *  You may obtain a copy of the License at:
 *
 *  http://www.apache.org/licenses/LICENSE-2.0
 *
 *  Unless required by applicable law or agreed to in writing, software
 *  distributed under the License is distributed on an "AS IS" BASIS,
 *  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *  See the License for the specific language governing permissions and
 *  limitations under the License.
 *
 ******************************************************************************/

/******************************************************************************
 *
 *  The original Work has been changed by NXP Semiconductors.
 *
 *  Copyright (C) 2013-2014 NXP Semiconductors
 *
 *  Licensed under the Apache License, Version 2.0 (the "License");
 *  you may not use this file except in compliance with the License.
 *  You may obtain a copy of the License at
 *
 *  http://www.apache.org/licenses/LICENSE-2.0
 *
 *  Unless required by applicable law or agreed to in writing, software
 *  distributed under the License is distributed on an "AS IS" BASIS,
 *  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *  See the License for the specific language governing permissions and
 *  limitations under the License.
 *
 ******************************************************************************/
/******************************************************************************
 *
 *  The original Work has been changed by Samsung Electronics.

 *
 *  Copyright (C) 2018 Samsung Electronics, System LSI Division
 *
 *  Licensed under the Apache License, Version 2.0 (the "License");
 *  you may not use this file except in compliance with the License.
 *  You may obtain a copy of the License at
 *
 *  http://www.apache.org/licenses/LICENSE-2.0
 *
 *  Unless required by applicable law or agreed to in writing, software
 *  distributed under the License is distributed on an "AS IS" BASIS,
 *  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *  See the License for the specific language governing permissions and
 *  limitations under the License.
 *
 ******************************************************************************/
#ifndef __CONFIG_H
#define __CONFIG_H

#ifdef __cplusplus
extern "C" {
#endif


int GetStrValue(const char* name, char* p_value, unsigned long len);//SLSI
int GetNumValue(const char* name, void* p_value, unsigned long len);//SLSI
int GetByteArrayValue(const char* name, char* pValue, long bufflen, long* len);//SLSI


void resetConfig(void);
int isConfigModified();
int updateConfigTimestamp();

#ifdef __cplusplus
};
#endif
extern const char * NAME_MIFARE_READER_ENABLE;
extern const char * NAME_FW_STORAGE;

extern const char * NAME_ISO_DEP_MAX_TRANSCEIVE;
extern const char * NAME_AID_MATCHING_PLATFORM;
extern const char * NAME_NFC_DEBUG_ENABLED;
extern const char * NAME_RF_STATUS_UPDATE_ENABLE;
extern const char * NAME_DEFAULT_ROUTE;
extern const char * NAME_DEFAULT_OFFHOST_ROUTE;
extern const char * NAME_DEFAULT_NFCF_ROUTE;
extern const char * NAME_DEFAULT_SYS_CODE_ROUTE;
extern const char * NAME_DEFAULT_SYS_CODE_PWR_STATE;
extern const char * NAME_DEVICE_HOST_WHITE_LIST;
extern const char * NAME_OFF_HOST_ESE_PIPE_ID;
extern const char * NAME_OFF_HOST_SIM_PIPE_ID;
extern const char * NAME_NFA_PROPRIETARY_CFG;
extern const char * NAME_PRESENCE_CHECK_ALGORITHM;

extern const char * NAME_OFFHOST_ROUTE_ESE;
extern const char * NAME_OFFHOST_ROUTE_UICC;
extern const char * NAME_DEFAULT_ISODEP_ROUTE;

/* default configuration */
extern const char * default_storage_location;

#endif
