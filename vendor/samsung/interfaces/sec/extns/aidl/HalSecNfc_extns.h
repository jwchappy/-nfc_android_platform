/******************************************************************************
 *
 *  Copyright 2023 Samsung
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

#ifndef __NFC_SEC_HAL_EXTNS_2_0__
#define __NFC_SEC_HAL_EXTNS_2_0__
#include <hardware/nfc.h>

/*************************************
 * NFC HAL API prototype
 *************************************/

// [START] NPT
int nfc_hal_npt_control(uint16_t npt_type);
// [END] NPT

void nfc_hal_kernel_debug(); /* [H17081401] */
int nfc_hal_nci_log_dump(uint8_t action);
std::string nfc_hal_get_persist_nci_log(uint8_t idx);

std::string nfc_hal_prop_get( char const* key );
void nfc_hal_prop_set(char const*key, char const* value);
void nfc_hal_set_property_info(char const *key, char const* value);

//HIDL ISehNfc 2.0
bool nfc_hal_is_setable_property(char const *key, char const* value);
bool nfc_hal_is_npt_support();
bool nfc_hal_npt_control_enable();
bool nfc_hal_npt_control_disable();
bool nfc_hal_is_kernel_printible();
bool resetESE();

#endif  // __NFC_SEC_HAL_EXTNS_2_0__
