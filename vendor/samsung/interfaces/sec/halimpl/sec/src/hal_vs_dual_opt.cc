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

#include <hardware/nfc.h>

#include <cutils/properties.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "hal.h"
#include "hal_msg.h"
#include "osi.h"
#include "util.h"

const uint8_t DUAL_IMAGE_TYPE_RF_REG = 3;
const uint8_t DUAL_IMAGE_TYPE_SW_REG = 4;
const uint8_t DUAL_IMAGE_TYPE_SW_MODEL_OPT = 5;
const uint8_t DUAL_IMAGE_TYPE_FW = 6;

/***************************************
* dual option Msg define ( temp )
***************************************/
const uint8_t NCI_PROP_DUAL_OPTION_OID = 0x2A;

/********** SUB OID for option cmd( oid: 0x2A ************/
const uint8_t NCI_PROP_OPTION_SUB_OID_GET_VER = 0x00;
const uint8_t NCI_PROP_OPTION_SUB_OID_START_UPDATE = 0x01;
const uint8_t NCI_PROP_OPTION_SUB_OID_SET_OPTION = 0x02;
const uint8_t NCI_PROP_OPTION_SUB_OID_STOP_UPDATE = 0x03;
const uint8_t SW_VERSION_IDX_IN_RSP = 15;// 15

const char* SW_OPTION_STORAGE_NAME = "/data/vendor/nfc/sw_model_option.bin";

bool IS_DUAL_OPT_CHIPS(tNFC_HAL_FW_BL_INFO* bl) {
  return ((SNFC_N74 == bl->version[0]) || (SNFC_N84 <= bl->version[0]));
}

size_t nfc_hal_vs_get_reg_dual_Opt(int id, tNFC_NCI_PKT *pkt) {
  char field_name[50];
  size_t size;

  sprintf(field_name, "%s%d", cfg_name_table[CFG_RF_REG], id);
  size = get_config_byteArry(field_name, pkt->payload + 1, NCI_MAX_PAYLOAD - 1);
  if (size > 0) {
    pkt->oct0 = NCI_MT_CMD | NCI_PBF_LAST | NCI_GID_PROP;
    pkt->oid = NCI_PROP_SET_RFREG;
    pkt->len = size + 1;
    pkt->payload[0] = id;
    size += 4;
  }
  return size;
}

/* [201603] Single SKU */
bool hal_vs_get_option_images(tNFC_HAL_VS_INFO_DUAL_OPT *vs) {
  bool is_need_to_update = false;

  if (vs->rf_reg_binary != NULL) free(vs->rf_reg_binary);
  if (vs->sw_reg_binary != NULL) free(vs->sw_reg_binary);

  vs->rf_reg_binary = nfc_hal_get_update_image_dual_Opt(DUAL_IMAGE_TYPE_RF_REG, false, &is_need_to_update);
  vs->sw_reg_binary = nfc_hal_get_update_image_dual_Opt(DUAL_IMAGE_TYPE_SW_REG, false, &is_need_to_update);

  uint8_t rf_len = vs->rf_reg_binary[0];
  if (rf_len > 0 && rf_len <= sizeof(vs->rf_reg_hdr.reg_size)) {
    memcpy(&vs->rf_reg_hdr.reg_size, vs->rf_reg_binary + 1, rf_len);
    vs->rf_reg_hdr.reg = vs->rf_reg_binary + rf_len + 1;
  } else {
    OSI_loge("HAL: Invalid RF reg size detected (%d)", rf_len);
  }

  uint8_t sw_len = vs->sw_reg_binary[0];
  if (sw_len > 0 && sw_len <= sizeof(vs->sw_reg_hdr.reg_size)) {
    memcpy(&vs->sw_reg_hdr.reg_size, vs->sw_reg_binary + 1, sw_len);
    vs->sw_reg_hdr.reg = vs->sw_reg_binary + sw_len + 1;
  } else {
    OSI_loge("HAL: Invalid SW reg size detected (%d)", sw_len);
  }

  nfc_hal_get_sw_model_opt(vs->sw_reg_binary, &is_need_to_update);

  if (is_need_to_update == true) {
    nfc_sw_getver_from_image_dual_Opt(vs->swreg_img_version, vs);
    nfc_rf_getver_from_image_dual_Opt(vs->rfreg_img_version, vs);
  }

  return is_need_to_update;
}
/* [201603] End */

/* START [191227] Register version reset */
void hal_vs_reset_dual_opt_version(tNFC_HAL_VS_INFO_DUAL_OPT *vs) {
  memset(vs->rfreg_version, 0, 8);
  memset(vs->swreg_version, 0, 8);
}
/* END [191227] Register version reset */

/* [201603] Single SKU */

void hal_vs_set_reg_version_dual_Opt(tNFC_HAL_VS_INFO_DUAL_OPT *vs, tNFC_NCI_PKT *pkt) {

  vs->rfreg_number_version[0] = NCI_PAYLOAD(pkt)[0] >> 4;  // main version
  vs->rfreg_number_version[1] =
      NCI_PAYLOAD(pkt)[0] & (~(0xf << 4));            // sub version
  vs->rfreg_number_version[2] = NCI_PAYLOAD(pkt)[1];  // patch version
  vs->rfreg_number_version[3] =
        NCI_PAYLOAD(pkt)[11];  // minor version (number version)

  memcpy(vs->rfreg_version, NCI_PAYLOAD(pkt) + 5, 5);
  memcpy(vs->rfreg_version + 5, NCI_PAYLOAD(pkt) + 12, 3);


  vs->swreg_number_version[0] = NCI_PAYLOAD(pkt)[SW_VERSION_IDX_IN_RSP+0] >> 4;  // main version
  vs->swreg_number_version[1] =
        NCI_PAYLOAD(pkt)[SW_VERSION_IDX_IN_RSP+0] & (~(0xf << 4));            // sub version
  vs->swreg_number_version[2] = NCI_PAYLOAD(pkt)[SW_VERSION_IDX_IN_RSP+1];  // patch version
  vs->swreg_number_version[3] =
        NCI_PAYLOAD(pkt)[SW_VERSION_IDX_IN_RSP+11];  // minor version (number version)

  memcpy(vs->swreg_version, NCI_PAYLOAD(pkt) + 5 + SW_VERSION_IDX_IN_RSP, 5);
  memcpy(vs->swreg_version + 5, NCI_PAYLOAD(pkt) + 12 + SW_VERSION_IDX_IN_RSP, 3);

}
/* [201603] End */

/* [201603] Single SKU */

bool hal_vs_check_reg_update_dual_Opt(tNFC_HAL_VS_INFO_DUAL_OPT *vs) {
  bool is_update = false;
  char rfreg_date_version_buffer[30];
  char rfreg_num_version_buffer[10];

  char swreg_date_version_buffer[30];
  char swreg_num_version_buffer[10];

  char reg_csc_buffer[10];

  // set rf register version to structure
  memset(rfreg_date_version_buffer, 0, 30);
  memset(rfreg_num_version_buffer, 0, 10);
  memset(swreg_date_version_buffer, 0, 30);
  memset(swreg_num_version_buffer, 0, 10);
  memset(reg_csc_buffer, 0, 10);

  sprintf(rfreg_date_version_buffer, "%d/%d/%d/%d.%d.%d",
          (vs->rfreg_version[0] >> 4) + 14, vs->rfreg_version[0] & 0xF,
          vs->rfreg_version[1], vs->rfreg_version[2], vs->rfreg_version[3],
          vs->rfreg_version[4]);
  OSI_logd("RF Version (F/W) : %s", rfreg_date_version_buffer);

  sprintf(swreg_date_version_buffer, "%d/%d/%d/%d.%d.%d",
          (vs->swreg_version[0] >> 4) + 14, vs->swreg_version[0] & 0xF,
          vs->swreg_version[1], vs->swreg_version[2], vs->swreg_version[3],
          vs->swreg_version[4]);
  OSI_logd("SW Version (F/W) : %s", swreg_date_version_buffer);

  is_update = hal_vs_get_option_images(vs);

  if (is_update == true) {
    sprintf(rfreg_date_version_buffer, "%d/%d/%d/%d.%d.%d",
            (vs->rfreg_img_version[0] >> 4) + 14,
            vs->rfreg_img_version[0] & 0xF, vs->rfreg_img_version[1],
            vs->rfreg_img_version[2], vs->rfreg_img_version[3],
            vs->rfreg_img_version[4]);
    OSI_logd("RF Version (BIN) : %s", rfreg_date_version_buffer);

    memcpy(vs->rfreg_version, vs->rfreg_img_version, RFREG_VERSION_SIZE);
  } else {
    OSI_loge("hal_vs_check_rfreg_update return false");
  }

  if (is_update == true) {
    sprintf(swreg_date_version_buffer, "%d/%d/%d/%d.%d.%d",
            (vs->swreg_img_version[0] >> 4) + 14,
            vs->swreg_img_version[0] & 0xF, vs->swreg_img_version[1],
            vs->swreg_img_version[2], vs->swreg_img_version[3],
            vs->swreg_img_version[4]);
    OSI_logd("SW Version (BIN) : %s", swreg_date_version_buffer);

    memcpy(vs->swreg_version, vs->swreg_img_version, RFREG_VERSION_SIZE);
  } else {
    OSI_loge("hal_vs_check_rfreg_update return false");
  }

  sprintf(reg_csc_buffer, "%c%c%c", vs->swreg_version[5],
          vs->swreg_version[6], vs->swreg_version[7]);

  // Set properties
  ////////////////////////////////////need to changed code ///////////////////////////////

  if (is_update == true) {
    sprintf(rfreg_num_version_buffer, "%02X", vs->rfreg_img_number_version[3]);
    sprintf(swreg_num_version_buffer, "%02X", vs->swreg_img_number_version[3]);
  }
  else {
    sprintf(rfreg_num_version_buffer, "%02X", vs->rfreg_number_version[3]);
    sprintf(swreg_num_version_buffer, "%02X", vs->swreg_number_version[3]);
  }

  OSI_logd("RF Register Display Version : %s", rfreg_num_version_buffer);
  property_set(NFC_PROPERTY_RF_REG_DISPLAY_VERSION, rfreg_num_version_buffer);

  OSI_logd("vendor.nfc.fw.rfreg_ver is %s", rfreg_date_version_buffer);
  property_set(NFC_PROPERTY_RF_REG_VERSION, rfreg_date_version_buffer);

  OSI_logd("SW Register Display Version : %s", swreg_num_version_buffer);
  property_set(NFC_PROPERTY_SW_REG_DISPLAY_VERSION, swreg_num_version_buffer);

  OSI_logd("vendor.nfc.fw.swreg_ver is %s", swreg_date_version_buffer);
  property_set(NFC_PROPERTY_SW_REG_VERSION, swreg_date_version_buffer);

  if (is_update == true) {
    memcpy(vs->rfreg_final_number_version , vs->rfreg_img_number_version, 4);
    memcpy(vs->rfreg_final_version , vs->rfreg_img_version, DUAL_RFREG_VERSION_SIZE);

    memcpy(vs->swreg_final_number_version , vs->swreg_img_number_version, 4);
    memcpy(vs->swreg_final_version , vs->swreg_img_version, DUAL_SWREG_VERSION_SIZE);

  } else {
    memcpy(vs->rfreg_final_number_version , vs->rfreg_number_version, 4);
    memcpy(vs->rfreg_final_version , vs->rfreg_version, DUAL_RFREG_VERSION_SIZE);

    memcpy(vs->swreg_final_number_version , vs->swreg_number_version, 4);
    memcpy(vs->swreg_final_version , vs->swreg_version, DUAL_SWREG_VERSION_SIZE);
  }
  return is_update;

}

/* [201603] End */

#define REG_SECTION_SIZE 252

bool hal_vs_reg_update_dual_Opt_merge(tNFC_HAL_VS_INFO_DUAL_OPT *vs, uint8_t* data, size_t* total_size) {

  int next = (vs->cur_reg_hdr->reg_id * REG_SECTION_SIZE) + vs->cur_reg_hdr->bytes_already_sent_at_prev;
  size_t cur_size;
  bool is_need_to_connect_next = false;

  vs->cur_reg_hdr->reg_id++;

  if (vs->cur_reg_hdr->reg_size <= next) {

    if (vs->cur_reg_hdr->nxt == NULL)
      return false;
    else {
      vs->cur_reg_hdr = vs->cur_reg_hdr->nxt;
      next = 0;
    }
  }

  if (vs->cur_reg_hdr->reg_size - next < REG_SECTION_SIZE) {
    cur_size = vs->cur_reg_hdr->reg_size - next;
    is_need_to_connect_next = true;
  }
  else
    cur_size = REG_SECTION_SIZE;

  memcpy(data + 2, vs->cur_reg_hdr->reg + next, cur_size);

  *total_size = cur_size;

  while (is_need_to_connect_next == true) {
    if (vs->cur_reg_hdr->nxt != NULL) {
      size_t next_size;
      vs->cur_reg_hdr = vs->cur_reg_hdr->nxt;
      next_size = (REG_SECTION_SIZE - *total_size);
      if (next_size > (size_t)vs->cur_reg_hdr->reg_size)
        next_size = vs->cur_reg_hdr->reg_size;

      memcpy(data + 2 + *total_size, vs->cur_reg_hdr->reg, next_size);
      *total_size += next_size;
      vs->cur_reg_hdr->bytes_already_sent_at_prev = next_size;

      if ((*total_size == REG_SECTION_SIZE) || (vs->cur_reg_hdr->nxt == NULL))
        is_need_to_connect_next = false;

    } else {
      is_need_to_connect_next = false;
    }
  }
  return true;
}
/* [201603] Single SKU */
bool hal_vs_reg_update_dual_Opt(tNFC_HAL_VS_INFO_DUAL_OPT *vs, uint8_t oid) {
  uint8_t data[REG_SECTION_SIZE + 1 + 1]/*sub oid*/;
  uint32_t *check_sum;
  size_t size;
  int i;

  data[0] = oid;
  data[1] = vs->total_regid;

  if (hal_vs_reg_update_dual_Opt_merge(vs, data, &size) == false) return false;

  // checksum
  check_sum = (uint32_t *)(data + 2);
  for (i = 1; i <= (int)size; i += 4) vs->check_sum += *check_sum++;

  OSI_logd("Sent register #id: 0x%02X", vs->total_regid);
  vs->total_regid++;

  hal_vs_nci_send(NCI_PROP_DUAL_OPTION_OID, data, size + 1 + 1/*sub_oid*/);

  return true;
}
/* [201603] End */

/* [201603] Single SKU */
bool nfc_sw_getver_from_image_dual_Opt(uint8_t *swvreg_ver, tNFC_HAL_VS_INFO_DUAL_OPT *vs) {
  int position = 16;  // Default position of version information
  uint8_t value[16];
  memcpy(value, &vs->sw_reg_hdr.reg[vs->sw_reg_hdr.reg_size - position], 16);

  memcpy(swvreg_ver, value + 5, 5);       // Version information (time)
  memcpy(swvreg_ver + 5, value + 12, 3);  // ID (csc code)

  {
    vs->swreg_img_number_version[0] =
        value[0] >> 4;  // main version
    vs->swreg_img_number_version[1] =
        value[0] & (~(0xf << 4));  // sub version
    vs->swreg_img_number_version[2] =
        value[1];  // patch version
    vs->swreg_img_number_version[3] =
        value[11];  // minor version (number version)
  }
  return true;
}

bool nfc_rf_getver_from_image_dual_Opt(uint8_t *rf_reg_ver, tNFC_HAL_VS_INFO_DUAL_OPT *vs) {
  tNFC_HAL_FW_BL_INFO *bl = &nfc_hal_info.fw_info.bl_info;
  uint8_t value[16];
  int position = 16;  // Default position of version information

  memcpy(value, &vs->rf_reg_hdr.reg[vs->rf_reg_hdr.reg_size- position], 16);
  memcpy(value, &vs->rf_reg_hdr.reg[vs->rf_reg_hdr.reg_size- position], 16);
  memcpy(rf_reg_ver, value + 5, 5);     // Version information (time)


  if (SNFC_N74 <= bl->version[0]) {
    vs->rfreg_img_number_version[0] =
        value[0] >> 4;  // main version
    vs->rfreg_img_number_version[1] =
        value[0] & (~(0xf << 4));  // sub version
    vs->rfreg_img_number_version[2] =
        value[1];  // patch version
    vs->rfreg_img_number_version[3] =
        value[11];  // minor version (number version)
  }
  return true;
}

/* [201603] End */
