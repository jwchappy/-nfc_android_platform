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
#ifndef __NFC_SEC_HAL_VS_DUAL_OPT__
#define __NFC_SEC_HAL_VS_DUAL_OPT__

#include "hal_msg.h"


/***************************************
* States
***************************************/

/* VS sub-state */
typedef enum {
  VS_DUAL_INIT,
  VS_DUAL_W4_FILE_REG_RSP,
  VS_DUAL_W4_START_REG_RSP,
  VS_DUAL_W4_STOP_REG_RSP,
  VS_DUAL_W4_FINISH_UPDATE,
  VS_DUAL_W4_COMPLETE,
} eNFC_HAL_VS_STATE_DUAL_OPT;

/***************************************
* dual option Msg define ( temp )
***************************************/
extern const uint8_t NCI_PROP_DUAL_OPTION_OID;

/********** SUB OID for option cmd( oid: 0x2A ************/
extern const uint8_t NCI_PROP_OPTION_SUB_OID_GET_VER;
extern const uint8_t NCI_PROP_OPTION_SUB_OID_START_UPDATE;
extern const uint8_t NCI_PROP_OPTION_SUB_OID_SET_OPTION;
extern const uint8_t NCI_PROP_OPTION_SUB_OID_STOP_UPDATE;

/*********************************************************/


/***************************************
* Structures
***************************************/

/* VS related */
#define DUAL_RFREG_VERSION_SIZE 8
#define DUAL_SWREG_VERSION_SIZE 8

extern const uint8_t SW_VERSION_IDX_IN_RSP;// 15

extern const char* SW_OPTION_STORAGE_NAME;
#define SW_OPTION_SIZE (1)


extern const uint8_t DUAL_IMAGE_TYPE_RF_REG;//3
extern const uint8_t DUAL_IMAGE_TYPE_SW_REG;//4
extern const uint8_t DUAL_IMAGE_TYPE_SW_MODEL_OPT;//5
extern const uint8_t DUAL_IMAGE_TYPE_FW;//6

typedef struct  _dual_opt_hdr{
  uint8_t *reg;
  int reg_size;
  int reg_id;
  int bytes_already_sent_at_prev;
  struct _dual_opt_hdr* nxt;
} DUAL_OPT_REG_HDR_T;

typedef struct {
  eNFC_HAL_VS_STATE_DUAL_OPT state;

  int total_regid;
  DUAL_OPT_REG_HDR_T* cur_reg_hdr;

  //int rfregcnt;
  int propid;
  int propcnt;
  uint8_t lastoid;
 // char rfreg_file[256];
  uint8_t rfreg_version[DUAL_RFREG_VERSION_SIZE];
  uint8_t rfreg_img_version[DUAL_RFREG_VERSION_SIZE];
  uint8_t rfreg_final_version[DUAL_RFREG_VERSION_SIZE];

  uint8_t rfreg_number_version[4];
  uint8_t rfreg_img_number_version[4];
  uint8_t rfreg_final_number_version[4];

  uint8_t swreg_version[DUAL_SWREG_VERSION_SIZE];
  uint8_t swreg_img_version[DUAL_SWREG_VERSION_SIZE];
  uint8_t swreg_final_version[DUAL_SWREG_VERSION_SIZE];

  uint8_t swreg_number_version[4];
  uint8_t swreg_img_number_version[4];
  uint8_t swreg_final_number_version[4];

  uint32_t check_sum;
  /* [201603] Single SKU */
  unsigned char *rf_reg_binary;
  unsigned char *sw_reg_binary;

  DUAL_OPT_REG_HDR_T rf_reg_hdr;
  DUAL_OPT_REG_HDR_T sw_reg_hdr;

} tNFC_HAL_VS_INFO_DUAL_OPT;



/*************************************
 * NFC HAL functions.
 *************************************/
size_t nfc_hal_vs_get_reg_dual_Opt(int id, tNFC_NCI_PKT *pkt);
bool hal_vs_is_rfreg_file_dual_Opt(tNFC_HAL_VS_INFO_DUAL_OPT *vs);
/* [201603] Single SKU */
void hal_vs_set_reg_version_dual_Opt(tNFC_HAL_VS_INFO_DUAL_OPT *vs, tNFC_NCI_PKT *pkt);
/* [201603] End */
bool hal_vs_check_reg_update_dual_Opt(tNFC_HAL_VS_INFO_DUAL_OPT *vs);
bool hal_vs_reg_update_dual_Opt(tNFC_HAL_VS_INFO_DUAL_OPT *vs,  uint8_t oid) ;
/* [201603] Single SKU */
bool nfc_sw_getver_from_image_dual_Opt(uint8_t *devreg_ver, tNFC_HAL_VS_INFO_DUAL_OPT *vs);
bool nfc_rf_getver_from_image_dual_Opt(uint8_t *rfreg_ver, tNFC_HAL_VS_INFO_DUAL_OPT *vs);
/* [201603] End */


/* [201603] Single SKU */
// RF Register
uint8_t *nfc_hal_rf_get_reg_id_tmp_dual_Opt(void);
void nfc_hal_rf_set_reg_id_tmp_dual_Opt(uint8_t *new_id);
char *nfc_hal_rf_get_file_name_tmp_dual_Opt(void);
void nfc_hal_rf_set_file_tmp_dual_Opt(char *new_file_name, uint8_t option);
///bool nfc_hal_rf_is_default(void);
void nfc_hal_sw_set_id_dual_Opt(uint8_t *reg, int size, uint8_t *id);
int nfc_hal_option_get_reg_dual_Opt(uint8_t *reg_buffer, const char* file_name);


void nfc_hal_get_sw_model_opt(uint8_t* default_opt, bool* is_need_to_update);
uint8_t *nfc_hal_get_update_image_dual_Opt(int type, bool force, bool* is_need_to_update);
void nfc_vs_dual_sw_model_update(unsigned char* sw_option_img);
void select_image_set_fw_version_dual_Opt(uint8_t *data, int length);
void select_image_set_rf_version_dual_Opt(uint8_t *data, int length);
void select_image_set_sw_opt_version_dual_Opt(uint8_t *data, int length);
void select_image_set_chip_code_dual_Opt(char *code);


#endif

