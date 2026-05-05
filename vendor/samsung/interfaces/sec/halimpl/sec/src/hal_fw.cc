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
 *
 */

#include <hardware/nfc.h>
#include <openssl/sha.h>
//[START] WR for EVT_Transaction to under FW V1.1.13
#include <unistd.h>
//[END] WR for EVT_Transaction to under FW V1.1.13
#include <malloc.h>
#include <string.h>

#include "device.h"
#include "hal.h"
#include "hal_msg.h"
#include "osi.h"
#include "product.h"
#include "util.h"

size_t __send_to_bootloader(eNFC_FW_BLTYPE type, uint8_t code, uint8_t *data,
                            size_t len) {
  tNFC_FW_PKT pkt;
  size_t ret;

  if (len > FW_DATA_PAYLOAD_MAX) {
    OSI_loge("Large paramLen (MAX:%d, Request:%d)", FW_DATA_PAYLOAD_MAX, (int)len);
    return 0;
  }

  pkt.type = nfc_hal_info.fw_info.seq_no | type;
  nfc_hal_info.fw_info.seq_no ^= 0x80;
  pkt.code = code;
  pkt.len = (uint16_t)len;  // 2bytes, little endian

  memcpy(FW_PAYLOAD(&pkt), data, len);
  ret = (size_t)device_write((uint8_t *)&pkt, FW_HDR_SIZE + len);
  if (ret != FW_HDR_SIZE + len) OSI_loge("Failed to send header");

  return ret;
}

size_t nfc_fw_send_cmd(eNFC_FW_BLCMD cmd, uint8_t *param, size_t paramLen) {
  size_t ret = 0;

  ret = __send_to_bootloader(FW_MSG_CMD, cmd, param, paramLen);

  if (ret > FW_HDR_SIZE) ret -= FW_HDR_SIZE;

  return ret;
}

int nfc_fw_send_data(uint8_t *data, int len) {
  size_t ret = 0;

  ret = __send_to_bootloader(FW_MSG_DATA, 0, data, len);

  if (ret > FW_HDR_SIZE) ret -= FW_HDR_SIZE;

  return ret;
}

int fw_read_payload(tNFC_HAL_MSG *msg) {
  tNFC_FW_PKT *fw_pkt = &msg->fw_packet;
  uint8_t len_high;
  int ret;

  // Read high length byte
  ret = device_read(&len_high, 1);

#ifdef CONFIG_SECURE_BL
  tNFC_HAL_FW_INFO *fw = &nfc_hal_info.fw_info;
  tNFC_HAL_FW_BL_INFO *bl = &fw->bl_info;
  uint16_t fw_len = fw_pkt->len + (len_high << 8);

  if ((bl->version[0] >= SNFC_SEN6) && (nfc_hal_info.cfg.secure_bl == 1)) {
    if ((ret != 1) || (fw_len > (NCI_MAX_PAYLOAD + 1))) {
      OSI_mem_free((tOSI_MEM_HANDLER)msg);
      OSI_loge("Failed to read length(high) of bootloader cmd");
      return ret;
    }
    fw_pkt->len = fw_len;
  }
  else
#endif
  {
    if (ret != 1) {
      OSI_mem_free((tOSI_MEM_HANDLER)msg);
      OSI_loge("Failed to read length(high) of bootloader cmd");
      return ret;
    }

    uint32_t next_len = fw_pkt->len + (len_high << 8);
    if (next_len > (NCI_CTRL_SIZE + 1)) {
      OSI_loge("Invalid FW payload len: %u (Max: %d)", next_len, NCI_CTRL_SIZE);
      OSI_mem_free((tOSI_MEM_HANDLER)msg);
      return -1;
    }

    fw_pkt->len = next_len;
  }

  // Read payload
  ret = device_read(fw_pkt->payload, fw_pkt->len);
  if (ret != (int)fw_pkt->len) {
    OSI_mem_free((tOSI_MEM_HANDLER)msg);
    OSI_loge("Failed to read payload");
    return ret;
  }

  data_trace("Recv", NCI_HDR_SIZE + 1 + ret, msg->param);
  return ret;
}

int nfc_fw_cal_next_frame_length(tNFC_HAL_FW_INFO *fw, int max) {
  int len;
  int sector = fw->target_sector;
  int size = (int)fw->bl_info.sector_size;
  unsigned int cur = fw->image_info.cur;

  len = ((sector + 1) * size) - cur;

  if (len < 0) return len;
  return (len > max) ? max : len;
}

/* [201603] Single SKU */
bool nfc_fw_get_image(tNFC_HAL_FW_INFO *fw, uint8_t keyType, bool force) {
  tNFC_HAL_FW_IMAGE_INFO *img = &fw->image_info;
//START [NFC2631] separate the option.
  tNFC_HAL_FW_BL_INFO *bl = &fw->bl_info;
  bool isUpdate = false;
//END [NFC2631] separate the option.
  struct {
    uint8_t release_ver[12];
    uint8_t fw_ver[8];
    uint32_t sig_addr;
    uint32_t sig_size;
    uint32_t img_addr;
    uint32_t sector_num;
    uint32_t custom_sig_addr;
    uint32_t custom_sig_size;
  } header;
  double dataLen;
  if (IS_DUAL_OPT_CHIPS(bl)) {
    img->binary = nfc_hal_get_update_image_dual_Opt(DUAL_IMAGE_TYPE_FW, force, &isUpdate);
  }
  else {
    img->binary = nfc_hal_get_update_image(IMAGE_TYPE_FW, force);
  }

  if (img->binary == NULL) return false;
  OSI_logd("Get update image is succesed");

  // Get header information
  memcpy(&header, img->binary, sizeof(header));

  if (keyType == 0) {  // General key
    img->signature = img->binary + header.sig_addr;
    img->signatureLen = header.sig_size;
  } else {  // Customer key
    img->signature = img->binary + header.custom_sig_addr;
    img->signatureLen = header.custom_sig_size;
  }

#ifdef CONFIG_SECURE_BL
  // Get mdc
  img->sector_num = header.sector_num;
  img->mdc = img->binary + (header.sig_addr + header.sig_size*2);
  img->mdcCur = 0;
#endif

  // Get data
  dataLen = header.sector_num * fw->bl_info.sector_size;
  if (dataLen > (double)0xFFFFFFFF) {
    OSI_loge("Too large length: %f", dataLen);
    free(img->binary);
    memset(img, 0, sizeof(tNFC_HAL_FW_IMAGE_INFO));
    img->binary = NULL;
    return false;
  } else {
    img->rawData = img->binary + header.img_addr;
    img->rawDataLen = dataLen;
  }

  // get hash
  if (SNFC_N74 > fw->bl_info.version[0])
    img->hashCodeLen = SHA_DIGEST_LENGTH;
  else
    img->hashCodeLen = SHA256_DIGEST_LENGTH;

  img->hashCode = (uint8_t *)malloc(img->hashCodeLen);
  if (img->hashCode == NULL) {
    OSI_loge("Failed to memory allocation");
    free(img->binary);
    memset(img, 0, sizeof(tNFC_HAL_FW_IMAGE_INFO));
    img->binary = NULL;
    return false;
  }

  { /* open ssl */
    if (SNFC_N74 > fw->bl_info.version[0]) {
      SHA_CTX sha_ctx;
      SHA1_Init(&sha_ctx);
      SHA1_Update(&sha_ctx, img->rawData, img->rawDataLen);
      SHA1_Final(img->hashCode, &sha_ctx);
    } else {
      SHA256_CTX sha_ctx;
      SHA256_Init(&sha_ctx);
      SHA256_Update(&sha_ctx, img->rawData, img->rawDataLen);
      SHA256_Final(img->hashCode, &sha_ctx);
    }
  }

  // Version
  memcpy(&fw->image_ver, header.fw_ver + 4, sizeof(tNFC_HAL_FW_VER_INFO));

  return true;
}
/* [201603] End */

/* [201603] Single SKU */
void nfc_fw_free_image(tNFC_HAL_FW_INFO *fw) {
  tNFC_HAL_FW_IMAGE_INFO *img = &fw->image_info;
  if (img->hashCode) free(img->hashCode);
  if (img->binary) free(img->binary);
  memset(img, 0, sizeof(tNFC_HAL_FW_IMAGE_INFO));
}
/* [201603] End */

bool nfc_fw_force_update_check(tNFC_HAL_FW_INFO *fw) {
  int update_mode = 0;
  uint8_t bl_support = get_product_support_fw(fw->bl_info.product);

  OSI_logd("Image Version: %02x.%02x.%02x", fw->image_ver.major,
           fw->image_ver.build1, fw->image_ver.build2);
  OSI_logd("F/W   Version: %02x.%02x.%02x", fw->fw_ver.major, fw->fw_ver.build1,
           fw->fw_ver.build2);

  if ((bl_support != SNFC_UNKNOWN) &&
      ((fw->image_ver.major & 0xF0) != bl_support)) {
    OSI_loge(
        "This product does not support %x.x.x version of fw. supporting fw "
        "version: %x.x.x",
        ((fw->image_ver.major & 0xF0) >> 4), bl_support >> 4);
    return false;
  }

  if (get_config_int(cfg_name_table[CFG_UPDATE_MODE], &update_mode))
    OSI_logd("F/W Update mode is %d", update_mode);

  //[START] WR for EVT_Transaction to under FW V1.1.13
  if (fw->image_ver.major <= 0x11 && fw->image_ver.build2 < 0x0D) {
    OSI_logd("Under the FW v1.1.13 in the system ");
    /*check the hci_nv_file if existing */
    if (access("/data/nfc/nfaStorage.bin1", F_OK) < 0) {
      OSI_loge("nfaStorage.bin1 file is not existing");
      OSI_loge("Force FW update will be executed");
      return true;
    }
  }
  //[END] WR for EVT_Transaction to under FW V1.1.13




  if(update_mode == FW_UPDATE_BY_UPPER_VER){  //case FW_UPDATE_BY_UPPER_VER:  // Image > F/W
    if (fw->image_ver.major > fw->fw_ver.major)
      return true;
    else if (fw->image_ver.major < fw->fw_ver.major)
      return false;

    if (fw->image_ver.build1 > fw->fw_ver.build1)
      return true;
    else if (fw->image_ver.build1 < fw->fw_ver.build1)
      return false;

    if (fw->image_ver.build2 > fw->fw_ver.build2)
      return true;
  }
  else if (update_mode == FW_UPDATE_BY_FORCE_VER){ //case FW_UPDATE_BY_FORCE_VER:  // Force!
    return true;
  }
  else if ((fw->image_ver.major != fw->fw_ver.major) ||    //default:  // Image != F/W
      (fw->image_ver.build1 != fw->fw_ver.build1) ||
      (fw->image_ver.build2 != fw->fw_ver.build2)){
    return true;
  }

  return false;
}

#ifdef CONFIG_SECURE_BL
#define SECURE_BL_MAC_SIZE          36
#define SECURE_BL_CONFIG_SIZE        3
#define SECURE_BL_NO_ERASE_IDX_SIZE 16

size_t nfc_fw_get_secu_bl_cmd(tNFC_HAL_FW_IMAGE_INFO *img, uint8_t *data) {
  bool ret = false;
  int encrypt_flag = 0;
  int not_erase_idx_cnt = 0;
  uint8_t mdc_array_idx = 0;

  ret = get_config_int("SECURE_BL_ENCRYPT_FLAG", &encrypt_flag);
  if (ret == false)
    OSI_loge("cannot find secure bootloader encrypt flag property");
  not_erase_idx_cnt = get_config_byteArry("SECURE_BL_NOT_ERASE_IDXS", &data[3], SECURE_BL_NO_ERASE_IDX_SIZE); // not erase index

  data[0] = encrypt_flag;             // encrypt flag
  data[1] = img->sector_num & 0xFF;   // sector count
  data[2] = not_erase_idx_cnt & 0xFF; // not erase idx cnt

  // calculate mcd start index
  mdc_array_idx = SECURE_BL_CONFIG_SIZE + not_erase_idx_cnt;
  // first mdc 36 bytes
  memcpy(&data[mdc_array_idx], img->mdc, SECURE_BL_MAC_SIZE);
  // add mdc size
  img->mdcCur = SECURE_BL_MAC_SIZE;

  return SECURE_BL_CONFIG_SIZE + SECURE_BL_MAC_SIZE + not_erase_idx_cnt;
}

size_t nfc_fw_get_next_mdc(tNFC_HAL_FW_IMAGE_INFO *img, uint8_t *data) {
  // next mdc 36byte
  memcpy(data, img->mdc + img->mdcCur, SECURE_BL_MAC_SIZE);
  // add mdc size
  img->mdcCur += SECURE_BL_MAC_SIZE;

  return SECURE_BL_MAC_SIZE;
}
#endif

void fw_force_update() {
  // TODO: Timeout handle
  tNFC_HAL_FW_INFO *fw = &nfc_hal_info.fw_info;
  tNFC_HAL_FW_IMAGE_INFO *img = &fw->image_info;
  tNFC_HAL_FW_BL_INFO *bl = &fw->bl_info;
  uint8_t data[64] = {0x00};
#ifdef CONFIG_SECURE_BL
  size_t data_size = 0;
#endif

  OSI_loge("Try to F/W update!");

  device_set_mode(NFC_DEV_MODE_BOOTLOADER);
  // TODO: error handle
  /* [201603] Single SKU */
  if (nfc_fw_get_image(fw, bl->version[NFC_HAL_BL_VER_KEYINFO], true))
  /* [201603] End */
  {
#ifdef CONFIG_SECURE_BL
    if ((bl->version[0] >= SNFC_SEN6) && (nfc_hal_info.cfg.secure_bl == 1)) {
      data_size = nfc_fw_get_secu_bl_cmd(img, data);
      nfc_fw_send_cmd(FW_CMD_ENTER_UPDATEMODE, data, data_size);
    }
    else
#endif
    {
      TO_LITTLE_ARRY(&data[0], img->hashCodeLen, 2);
      TO_LITTLE_ARRY(&data[2], img->signatureLen, 2);
      nfc_fw_send_cmd(FW_CMD_ENTER_UPDATEMODE, data, 4);
    }
    fw->state = FW_W4_ENTER_UPDATEMODE_RSP;
    nfc_hal_info.flag |= HAL_FLAG_FORCE_FW_UPDATE;
    nfc_hal_info.state = HAL_STATE_FW;
  }
}
