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
 *   Author: Woonki Lee <woonki84.lee@samsung.com>
 *   Version: 2.0
 *
 */

#ifndef __NFC_SEC_PRODUCT__
#define __NFC_SEC_PRODUCT__

/* products */
typedef enum {
  SNFC_CHECKING = 0,
  SNFC_UNKNOWN = 0x10,
  SNFC_N3 = 0x30,
  SNFC_N5 = 0x50,
  SNFC_N5_5_0_0_0,
  SNFC_N5_5_0_0_1,
  SNFC_N5_5_0_x_2,
  // SNFC_N5_5_0_x_4,
  SNFC_N5P = 0x60,
  SNFC_N5P_5_0_x_3,
  SNFC_N5P_5_0_x_5,
  SNFC_N5P_5_0_x_7,
  SNFC_N7 = 0x70,
  SNFC_N7_7_0_0_x,
  SNFC_N74 = 0x74,
  SNFC_N8 = 0x80,
  SNFC_N81,
  SNFC_N82,
  SNFC_N84 = 0x84,
  SNFC_SEN4,
  SNFC_RN4V,
  SNFC_SN4V,
  SNFC_SEN6 = 0x90,
  SNFC_SEN6_91,
  SNFC_SN6VP = 0x92,
  SNFC_SN6H = 0x93,
  SNFC_RN6H = 0x94,
} eNFC_SNFC_PRODUCTS;

/* Products information */
struct _sproduct_info {
  eNFC_SNFC_PRODUCTS group;
  uint8_t major_version; // compare with fw major version ( not used. )
  const char *chip_name;
};

uint8_t productGroup(uint8_t product);

extern uint8_t _n3_bl_ver_list[][6];
extern uint8_t _n5_bl_ver_list[][6];
extern uint8_t _n7_bl_ver_list[][6];
extern uint8_t _n8_bl_ver_list[][6];
extern uint8_t _n9_bl_ver_list[][6];

eNFC_SNFC_PRODUCTS product_map(uint8_t *ver, uint16_t *base_address);

const char *get_product_name(uint8_t product);

uint8_t get_product_support_fw(uint8_t product);
#endif  //__NFC_SEC_PRODUCT__
