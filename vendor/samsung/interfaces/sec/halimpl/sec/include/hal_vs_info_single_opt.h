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
#ifndef __NFC_SEC_HAL_VS_SINGLE_OPT__
#define __NFC_SEC_HAL_VS_SINGLE_OPT__

#include "hal_msg.h"

/***************************************
* States
***************************************/

/* VS sub-state */
typedef enum {
  VS_SINGLE_INIT,
  VS_SINGLE_W4_GET_RFREG_VER_RSP,
  VS_SINGLE_W4_SET_RFREG_VER_RSP,
  VS_SINGLE_W4_START_RFREG_RSP,
  VS_SINGLE_W4_STOP_RFREG_RSP,
  VS_SINGLE_W4_FILE_RFREG_RSP,
  VS_SINGLE_W4_CFG_RFREG_RSP,
  VS_SINGLE_W4_PROP_RSP,
  VS_SINGLE_W4_COMPLETE,
} eNFC_HAL_VS_STATE_SINGLE_OPT;



/***************************************
* Structures
***************************************/

/* VS related */
#define RFREG_VERSION_SIZE 8
typedef struct {
  eNFC_HAL_VS_STATE_SINGLE_OPT state;
  int rfregid;
  int rfregcnt;
  int propid;
  int propcnt;
  uint8_t lastoid;
  char rfreg_file[256];
  uint8_t rfreg_version[RFREG_VERSION_SIZE];
  uint8_t rfreg_img_version[RFREG_VERSION_SIZE];
  uint8_t rfreg_final_version[RFREG_VERSION_SIZE];

  uint8_t rfreg_number_version[4];
  uint8_t rfreg_img_number_version[4];
  uint8_t rfreg_final_number_version[4];
  uint32_t check_sum;
  /* [201603] Single SKU */
  unsigned char *binary;
  uint8_t *rfreg;
  int rfreg_size;
  /* [201603] End */
} tNFC_HAL_VS_INFO_SINGLE_OPT;


/*************************************
 * NFC HAL functions.
 *************************************/
size_t nfc_hal_vs_get_rfreg(int id, tNFC_NCI_PKT *pkt);
bool hal_vs_is_rfreg_file(tNFC_HAL_VS_INFO_SINGLE_OPT *vs);
/* [201603] Single SKU */
void hal_vs_set_rfreg_version(tNFC_HAL_VS_INFO_SINGLE_OPT *vs, tNFC_NCI_PKT *pkt);
/* [201603] End */
bool hal_vs_check_rfreg_update(tNFC_HAL_VS_INFO_SINGLE_OPT *vs);
bool hal_vs_rfreg_update(tNFC_HAL_VS_INFO_SINGLE_OPT *vs);
/* [201603] Single SKU */
bool nfc_rf_getver_from_image(uint8_t *rfreg_ver, tNFC_HAL_VS_INFO_SINGLE_OPT *vs);
/* [201603] End */

/* [201603] Single SKU */
// RF Register
uint8_t *nfc_hal_rf_get_reg_id_tmp(void);
void nfc_hal_rf_set_reg_id_tmp(uint8_t *new_id);
char *nfc_hal_rf_get_file_name_tmp(void);
void nfc_hal_rf_set_file_tmp(char *new_file_name, uint8_t option);
bool nfc_hal_rf_is_default(void);
bool nfc_hal_rf_is_one_binary(void);
void nfc_hal_rf_set_id(uint8_t *reg, int size, uint8_t *id);
int nfc_hal_rf_get_reg(uint8_t *reg_buffer, int reg_buffer_size);

extern const int IMAGE_TYPE_FW;
extern const int IMAGE_TYPE_RF_REG;
uint8_t *nfc_hal_get_update_image(int type, bool force);
void select_image_set_fw_version(uint8_t *data, int length);
void select_image_set_rf_version(uint8_t *data, int length);
void select_image_set_chip_code(char *code);

#endif

