/*
 *    Copyright (C) 2013 SAMSUNG S.LSI
 *
 *   Licensed under the Apache License, Version 2.0 (the "License");
 *   you may not use this file except in compliance with the License.
 *   You may obtain a copy of the License at:
 *
 *   http://www.apache.org/licenses/LICENSE-2.0
 *
 *   Unless required by applicable law or agreed to in writing, software
 *   distributed under the License is distributed on an "AS IS" BASIS,
 *   WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *   See the License for the specific language governing permissions and
 *   limitations under the License.
 *
 *   Author:
 *
 */
#ifndef __NFC_SEC_HAL_VS_COMMON__
#define __NFC_SEC_HAL_VS_COMMON__


/***************************************
* States
***************************************/

/* VS sub-state */
typedef enum {
  VS_INIT,
  VS_SINGLE_W4_WORKING,
  VS_DUAL_W4_WORKING,
  VS_SET_PROP_FEATURE,
  VS_W4_COMPLETE,
} eNFC_HAL_VS_STATE;



/***************************************
* Structures
***************************************/
/* VS related */
typedef struct {
  eNFC_HAL_VS_STATE state;
} tNFC_HAL_VS_INFO_COMMON;

#endif

