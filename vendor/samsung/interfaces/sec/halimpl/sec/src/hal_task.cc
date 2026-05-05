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
#include <malloc.h>
#include <string.h>

#include "device.h"
#include "hal.h"
#include "hal_msg.h"
#include "osi.h"
#include "util.h"

#include <cutils/properties.h>

#ifdef CONFIG_COLDRESET
#include "hal_sen4.h"
#include "Config.h"

extern tNFC_HAL_FW_BL_INFO _bl;
extern tNFC_HAL_FW_BL_INFO * p_bl;

const uint8_t HAL_GRANT_SEND_NEXT = 0x00;
const uint8_t HAL_GRANT_WAIT_READ = 0x01;
const uint8_t HAL_GRANT_FINISH = 0x02;
#endif
uint32_t fw_update_state = 0;
/* START [181106] Patch for supporting NCI v2.0 */
// [1. NCI Version Management]
int gNciVersion = NCI_VER_1_0;         // 0x10 : NCI 1.0, 0x20 : NCI2.0
/* END [181106] Patch for supporting NCI v2.0 */

#ifdef CONFIG_SEC_FACTORY
static void nfc_hal_update_bl_version_property();
#endif

static void nfc_hal_state_switch(tNFC_HAL_MSG *msg, eHAL_STATE state) {
  tNFC_HAL_MSG *new_msg;

  new_msg = (tNFC_HAL_MSG *)OSI_mem_get(HAL_EVT_SIZE);
  if (!new_msg) {
    OSI_loge("Failed to memory allocate!");
    nfc_stack_cback(HAL_NFC_ERROR_EVT, HAL_NFC_STATUS_OK);
    return;
  }

  nfc_hal_info.state = state;
  memcpy(new_msg, msg, sizeof(HAL_EVT_SIZE));
  OSI_queue_put(nfc_hal_info.msg_q, (void *)new_msg);
}

void hal_sleep() {
  nfc_hal_info.flag &= ~HAL_FLAG_PROP_ONE_TIMER;
  nfc_hal_info.cfg.override_timeout = 0;
  device_sleep();
}

void hal_update_sleep_timer(void) {
  device_wakeup();

  /* workaround for double timer */
  if (nfc_hal_info.flag & HAL_FLAG_MASK_USING_TIMER) return;

  if (nfc_hal_info.flag & HAL_FLAG_PROP_ONE_TIMER)
    OSI_timer_start(nfc_hal_info.sleep_timer, nfc_hal_info.cfg.override_timeout,
                    (tOSI_TIMER_CALLBACK)hal_sleep, NULL);
  else
    OSI_timer_start(nfc_hal_info.sleep_timer, nfc_hal_info.cfg.sleep_timeout,
                    (tOSI_TIMER_CALLBACK)hal_sleep, NULL);
}

int __send_to_device(uint8_t *data, size_t len) {
  hal_update_sleep_timer();
  if (nfc_hal_info.nci_last_pkt)
    memcpy((void *)nfc_hal_info.nci_last_pkt, (void *)data, len);

  return device_write(data, len);
}

/* START [H15052701] */
int check_force_fw_update_mode() {
  uint8_t force_update_mode = 0;
  char check_update[PROPERTY_VALUE_MAX] = {0,};
  nfc_hal_get_property_info(NFC_PROPERTY_FORCE_FW_DOWNLOAD, check_update, "0");

  if(strlen(check_update) > 0) {
    force_update_mode = atoi(check_update);
    OSI_logd("force_update_mode : %d", force_update_mode);
    return force_update_mode;
  }

  return force_update_mode;
}
/* END [H15052701] */

void nfc_hal_open_sm(tNFC_HAL_MSG *msg) {
  tNFC_FW_PKT *fw_pkt = &msg->fw_packet;
  tNFC_HAL_FW_INFO *fw = &nfc_hal_info.fw_info;
  tNFC_HAL_FW_BL_INFO *bl = &fw->bl_info;
  size_t ret;

  switch (msg->event) {
    case HAL_EVT_OPEN:
#ifndef NFC_HAL_DO_NOT_USE_BOOTLOADER
      resetConfig();
      device_set_mode(NFC_DEV_MODE_BOOTLOADER);
      OSI_logd("Get Bootloader information.");
#ifdef CONFIG_COLDRESET
      p_bl=&_bl;
      OSI_logd("Set eSE delay time for SEN4, SN4V");
      sen4_boot_command_size = set_config_for_sen4();
      ret = nfc_fw_send_cmd(FW_CMD_GET_BOOTINFO, sen4_boot_command, sen4_boot_command_size);
#else
      ret = nfc_fw_send_cmd(FW_CMD_GET_BOOTINFO, NULL, 0);
#endif
      break;

    case HAL_EVT_READ:
      fw_read_payload(msg);
      if (fw_pkt->code != FW_RET_SUCCESS) {
        OSI_loge("Failed to get bootloader information. Return code: 0x%02X",
                 fw_pkt->code);
        nfc_stack_cback(HAL_NFC_OPEN_CPLT_EVT, HAL_NFC_STATUS_FAILED);
        break;
      }

      // store bootloader information from received data packet.
      memcpy(bl->version, fw_pkt->payload, sizeof(bl->version));
      bl->sector_size = FROM_LITTLE_ARRY(&fw_pkt->payload[4], 2);
      bl->page_size = FROM_LITTLE_ARRY( &fw_pkt->payload[6], 2);
      bl->frame_max_size = FROM_LITTLE_ARRY(&fw_pkt->payload[8], 2);
      bl->hw_buffer_size = FROM_LITTLE_ARRY(&fw_pkt->payload[10], 2);
      // search product information for using bootloader.
      bl->product = product_map(bl->version, &bl->base_address);
#ifdef CONFIG_COLDRESET
      if(isSEN4_4_Bootloader())
      {
        OSI_logd("[CCD]:(%x)", fw_pkt->payload[0xE]);
        // store bootloader information from received data packet.
        memcpy(p_bl->version, fw_pkt->payload, sizeof(p_bl->version));
        p_bl->sector_size = bl->sector_size;
        p_bl->page_size = bl->page_size;
        p_bl->frame_max_size = bl->frame_max_size;
        p_bl->hw_buffer_size = bl->hw_buffer_size;
        // search product information for using bootloader.
        p_bl->product = product_map(p_bl->version, &bl->base_address);

      }
#endif
      OSI_logd(
          "Bootloader: Version %02x.%02x.%02x.%02x(N%d), Sector size: %d, Page "
          "Size: %d",
          bl->version[0], bl->version[1], bl->version[2], bl->version[3],
          (bl->product >> 8), bl->sector_size, bl->page_size);

      if (bl->product != SNFC_UNKNOWN) {
        OSI_logd("bl->product 0x%03X!!: %s", bl->product,
                 get_product_name(bl->product));
      } else {
        OSI_logd("F/W Direct Mode! , bl->product 0x%03X!!: %s", bl->product,
                 get_product_name(bl->product));

        // Get Base Address from libnfc-sec-hal.conf file.
        if (get_config_int(cfg_name_table[CFG_FW_BASE_ADDRESS],
                          (int *) &bl->base_address))
          OSI_logd("F/W Base Address : 0x%x", bl->base_address);
        else {
          msg->event = HAL_EVT_COMPLETE_FAILED;
          nfc_hal_state_switch(msg, HAL_STATE_OPEN);
          OSI_loge("Doesn't support 'F/W Direct Mode'.");
          break;
        }
      }

      if (SNFC_N74 <= bl->version[0]) {
        bl->base_address = FROM_LITTLE_ARRY(&fw_pkt->payload[12], 2);
      }
      /* [201603] Single SKU */
      // Remove code
      /* [201603] End */

      ret = 0;
      if (get_config_int(cfg_name_table[CFG_UPDATE_MODE], (int *)&ret))
        OSI_logd("F/W Update mode is %d", (int)ret);
      nfc_hal_info.state = HAL_STATE_POSTINIT;
      nfc_hal_info.flag &= ~HAL_FLAG_FORCE_FW_UPDATE;
      /*force update for libnfc-sec-hal.conf */
      if ((ret >= FW_UPDATE_BY_FORCE_VER) ||
          (check_force_fw_update_mode() == 1)) {
#ifdef CONFIG_COLDRESET
       if(isSEN4_4_Bootloader()){
         msg->event = HAL_EVT_SEN4_4;
         nfc_hal_info.sen4_info.state = SEN4_FORCE_FIRMWARE_DOWNLOAD;
         if(p_bl->version[3]==0x03)//SEN4 BL 3version workaround
           nfc_hal_info.sen4_info.state = SEN4_T4T_RECOVERY;
         nfc_hal_state_switch(msg, HAL_STATE_SEN4);
         break;
       }
#endif
        OSI_logd("NFC need to update FW!(force update)");
        fw_force_update();
        break;
      }
#ifdef CONFIG_COLDRESET
      if(isSEN4_4_Bootloader()){
        // SEN4 BL 3version workaround
        if((p_bl->product == SNFC_SEN4) && (p_bl->version[3] == 0x03))
          OSI_loge("Set NFC_DEV_MODE_ON for SEN4 3rd BL ver.");
        else {
          msg->event = HAL_EVT_SEN4_4;
          nfc_hal_info.sen4_info.state = SEN4_OPEN;
          nfc_hal_state_switch(msg, HAL_STATE_SEN4);
          break;
        }
      }
#endif
      /*force update for libnfc-sec-hal.conf */
      device_set_mode(NFC_DEV_MODE_ON);

      if (bl->product < SNFC_N7) {
        hal_nci_send_reset();
        OSI_timer_start(nfc_hal_info.nci_timer, 1000,
                        (tOSI_TIMER_CALLBACK)fw_force_update, NULL);
      } else {
        nfc_hal_info.state = HAL_STATE_FW;
        nfc_hal_info.fw_info.state = FW_W4_NCI_PROP_FW_CFG;
        nfc_hal_info.flag |= HAL_FLAG_CLK_SET;

        /* Clock Rewrite support to N7. */
        hal_nci_send_prop_fw_cfg(bl->product);
        OSI_timer_start(nfc_hal_info.nci_timer, 1000,
                        (tOSI_TIMER_CALLBACK)fw_force_update, NULL);
      }
      break;

    case HAL_EVT_COMPLETE:
#endif
      OSI_logd("HAL_EVT_COMPLETE : Send HAL_NFC_OPEN_CPLT_EVT(ok)");
      device_set_mode(NFC_DEV_MODE_ON);
      nfc_hal_info.state = HAL_STATE_POSTINIT;
      nfc_stack_cback(HAL_NFC_OPEN_CPLT_EVT, HAL_NFC_STATUS_OK);
      break;

    case HAL_EVT_COMPLETE_FAILED:
      OSI_logd("HAL_EVT_COMPLETE_FAILED : Send HAL_NFC_OPEN_CPLT_EVT(failed)");
      device_set_mode(NFC_DEV_MODE_OFF);
      nfc_stack_cback(HAL_NFC_OPEN_CPLT_EVT, HAL_NFC_STATUS_FAILED);
      break;

    case HAL_EVT_TERMINATE:
      // TODO: terminate
      break;
    default:
      break;
  }
}

extern bool check_sec_mode () {
  char check_mode[PROPERTY_VALUE_MAX] = {0};

  if(nfc_hal_get_property_info(NFC_PROPERTY_SUPPORT_SIM1, check_mode, "") == true)
    OSI_logd("nfc.product.support.uicc : %s", check_mode);
  else
    OSI_loge("nfc.product.support.uicc : is not found");

  if(strlen(check_mode) > 0)
    return true;
  else
    return false;
}

//START [NFC2631] separate the option.
static void nfc_hal_postinit_set_single_opt(uint8_t evt, tNFC_NCI_PKT *pkt) {

  tNFC_HAL_VS_INFO_SINGLE_OPT* vs_single = &nfc_hal_info.vs_single_opt_info;

  if (evt == 0) {
    // Set RF register version
    hal_vs_set_rfreg_version(vs_single, pkt);
    select_image_set_rf_version(vs_single->rfreg_version,
                                  RFREG_VERSION_SIZE - 2);  // User 6 bytes
    if (NCI_OID(pkt) == NCI_PROP_GET_OPTION_META_OID)
      select_image_set_chip_code((char *)NCI_PAYLOAD(pkt) + 12);
    else if (NCI_OID(pkt) == NCI_PROP_GET_RFREG_VER)
      select_image_set_chip_code((char *)NCI_PAYLOAD(pkt) + 6);
  } else { //complete

    tNFC_HAL_FW_INFO *fw = &nfc_hal_info.fw_info;
    tNFC_HAL_FW_BL_INFO *bl = &fw->bl_info;
    uint8_t major_version = (fw->fw_ver.major >> 4) & 0xF;
    uint8_t minor_version = fw->fw_ver.major & 0xF;

    nfc_hal_info.flag |= HAL_FLAG_NTF_TRNS_ERROR | HAL_FLAG_RETRY_TRNS;
    nfc_hal_info.state = HAL_STATE_SERVICE;
    OSI_logd("Complete: CSC: %c%c%c",
        vs_single->rfreg_version[5], vs_single->rfreg_version[6], vs_single->rfreg_version[7]);
    OSI_logd("Complete: NFC FW Version: %x.%x.%d",
        major_version, minor_version, fw->fw_ver.build2);
    OSI_logd("Complete: NFC RF Version: %d/%d/%d/%d.%d.%d",
        (vs_single->rfreg_final_version[0] >> 4) + 14, vs_single->rfreg_final_version[0] & 0xF,
        vs_single->rfreg_final_version[1], vs_single->rfreg_final_version[2],
        vs_single->rfreg_final_version[3], vs_single->rfreg_final_version[4]);
    if (SNFC_N74 <= bl->version[0]) {
      OSI_logd("Complete: NFC RF Number Version: %d.%d.%d.%02X",
        vs_single->rfreg_final_number_version[0], vs_single->rfreg_final_number_version[1],
        vs_single->rfreg_final_number_version[2], vs_single->rfreg_final_number_version[3]);
    }
  }
}

static void nfc_hal_postinit_set_dual_opt(uint8_t evt, tNFC_NCI_PKT *pkt) {

  tNFC_HAL_VS_INFO_DUAL_OPT* vs = &nfc_hal_info.vs_dual_opt_info;

  if (evt == 0) {
    // Set RF register version
    hal_vs_set_reg_version_dual_Opt(vs, pkt);               // for getting chip option version
    //hal_vs_set_devreg_version(vs, pkt);
    select_image_set_rf_version_dual_Opt(vs->rfreg_version,
                                        DUAL_RFREG_VERSION_SIZE - 2);  // User 6 bytes  for chip_rf_version
    select_image_set_sw_opt_version_dual_Opt(vs->swreg_version,
                                            DUAL_SWREG_VERSION_SIZE - 2);  // User 6 bytes  for chip_sw_opt_version
    //select_image_set_sw_opt_version(vs->devreg_version ) ;
    select_image_set_chip_code_dual_Opt((char *)NCI_PAYLOAD(pkt) + 12 + SW_VERSION_IDX_IN_RSP);
  } else { //complete

    tNFC_HAL_FW_INFO *fw = &nfc_hal_info.fw_info;

    uint8_t major_version = (fw->fw_ver.major >> 4) & 0xF;
    uint8_t minor_version = fw->fw_ver.major & 0xF;

    nfc_hal_info.flag |= HAL_FLAG_NTF_TRNS_ERROR | HAL_FLAG_RETRY_TRNS;
    nfc_hal_info.state = HAL_STATE_SERVICE;

    OSI_logd("Complete: CSC: %c%c%c",
        vs->swreg_version[5], vs->swreg_version[6], vs->swreg_version[7]);
    OSI_logd("Complete: NFC FW Version: %x.%x.%d",
        major_version, minor_version, fw->fw_ver.build2);
    OSI_logd("Complete: NFC RF Version: %d/%d/%d/%d.%d.%d",
        (vs->rfreg_final_version[0] >> 4) + 14, vs->rfreg_final_version[0] & 0xF,
        vs->rfreg_final_version[1], vs->rfreg_final_version[2],
        vs->rfreg_final_version[3], vs->rfreg_final_version[4]);
    OSI_logd("Complete: NFC RF Number Version: %d.%d.%d.%02X",
        vs->rfreg_final_number_version[0], vs->rfreg_final_number_version[1],
        vs->rfreg_final_number_version[2], vs->rfreg_final_number_version[3]);
    OSI_logd("Complete: NFC SW Version: %d/%d/%d/%d.%d.%d",
        (vs->swreg_final_version[0] >> 4) + 14, vs->swreg_final_version[0] & 0xF,
        vs->swreg_final_version[1], vs->swreg_final_version[2],
        vs->swreg_final_version[3], vs->swreg_final_version[4]);
    OSI_logd("Complete: NFC SW Number Version: %d.%d.%d.%02X",
        vs->swreg_final_number_version[0], vs->swreg_final_number_version[1],
        vs->swreg_final_number_version[2], vs->swreg_final_number_version[3]);
  }
}


static bool is_NeedtoCheckOption(tNFC_NCI_PKT *pkt) {

  tNFC_HAL_FW_INFO *fw = &nfc_hal_info.fw_info;
  tNFC_HAL_FW_BL_INFO *bl = &fw->bl_info;

  if (NCI_OID(pkt) == NCI_PROP_DUAL_OPTION_OID)
    return true;
  else if (((SNFC_N74 <= bl->version[0]) && (NCI_OID(pkt) == NCI_PROP_GET_OPTION_META_OID)) ||
           ((SNFC_N74 > bl->version[0]) && (NCI_OID(pkt) == NCI_PROP_GET_RFREG_VER)))
    return true;
  return false;
}
static void hal_select_image_set_fw_version(tNFC_NCI_PKT *pkt) {
  tNFC_HAL_FW_INFO *fw = &nfc_hal_info.fw_info;
  tNFC_HAL_FW_BL_INFO *bl = &fw->bl_info;

  if (IS_DUAL_OPT_CHIPS(bl))
    select_image_set_fw_version_dual_Opt(NCI_MF_INFO(pkt),
                                NCI_MF_INFO_SIZE - 1);  // User only 3 bytes
  else
    select_image_set_fw_version(NCI_MF_INFO(pkt),
                                  NCI_MF_INFO_SIZE - 1);  // User only 3 bytes
}
//END [NFC2631] separate the option.
void nfc_hal_postinit_sm(tNFC_HAL_MSG *msg) {
  tNFC_NCI_PKT *pkt = &msg->nci_packet;
  tNFC_HAL_FW_INFO *fw = &nfc_hal_info.fw_info;
  tNFC_HAL_FW_BL_INFO *bl = &fw->bl_info;
  /* [201603] Single SKU */
//START [NFC2631] separate the option.
  tNFC_HAL_VS_INFO_COMMON* vs_common = &nfc_hal_info.vs_info_common;
//END [NFC2631] separate the option.
  /* [201603] End */

  switch (msg->event) {
    case HAL_EVT_CORE_INIT:
      if( !(nfc_hal_info.flag & HAL_FLAG_ALREADY_INIT) ) {
        OSI_logd("HAL_EVT_CORE_INIT : Send HAL_NFC_POST_INIT_CPLT_EVT(ok)");
        nfc_stack_cback(HAL_NFC_POST_INIT_CPLT_EVT, HAL_NFC_STATUS_OK);
        break;
      }

      /* [201603] Single SKU */
/* START [181106] Patch for supporting NCI v2.0 */
// [3. CORE_INIT Changes]
        if(gNciVersion != NCI_VER_2_0)
        {
         // Set FW version to system
            memcpy(&fw->fw_ver, NCI_MF_INFO(pkt), NCI_MF_INFO_SIZE);
            hal_select_image_set_fw_version(pkt);
        }
/* END [181106] Patch for supporting NCI v2.0 */
      fw->prop_feature = NCI_PROP_FEATURE_BYTE(pkt);
      // Get RF version and CSC code from the NFC chip
//START [NFC2631] separate the option.
      if (IS_DUAL_OPT_CHIPS(bl)) {
        uint8_t data[] = {NCI_PROP_OPTION_SUB_OID_GET_VER};
        hal_vs_nci_send(NCI_PROP_DUAL_OPTION_OID , data , sizeof(data));
      }
      else if (SNFC_N74 <= bl->version[0])
//END [NFC2631] separate the option.
        hal_vs_nci_send(NCI_PROP_GET_OPTION_META_OID, NULL, 0);
      else
        hal_vs_nci_send(NCI_PROP_GET_RFREG_VER, NULL, 0);
      /* [201603] End */

      break;

    case HAL_EVT_WRITE:
      if (NCI_GID(pkt) == NCI_GID_CORE) {
        if (NCI_OID(pkt) == NCI_CORE_RESET) {
/* START - VTS */
          if (nfc_hal_info.flag & HAL_FLAG_ALREADY_RESET) {
            if (*(&msg->nci_packet.len) == 0x00) { // Invalid CMD
              OSI_loge("VTS Debug: Invalid CMD");
              hal_nci_send(&msg->nci_packet);
              break;
            }
            goto complete;
          }
/* END - VTS */
          nfc_hal_info.flag |= HAL_FLAG_W4_CORE_RESET_RSP;
          OSI_timer_start(nfc_hal_info.nci_timer, 1000,
                          (tOSI_TIMER_CALLBACK)fw_force_update, NULL);
          OSI_logd("set flag to 0x%06X", nfc_hal_info.flag);
        } else if (NCI_OID(pkt) == NCI_CORE_INIT) {
          if (nfc_hal_info.flag & HAL_FLAG_ALREADY_INIT) goto complete;

          nfc_hal_info.flag |= HAL_FLAG_W4_CORE_INIT_RSP;
          OSI_timer_start(nfc_hal_info.nci_timer, 1000,
                          (tOSI_TIMER_CALLBACK)nci_init_timeout, NULL);
          OSI_logd("set flag to 0x%06X", nfc_hal_info.flag);
        }
      }
      hal_nci_send(&msg->nci_packet);
      break;

    case HAL_EVT_READ:
      nci_read_payload(msg);
      if (NCI_GID(pkt) == NCI_GID_CORE) {
        if (NCI_OID(pkt) == NCI_CORE_RESET) {
          OSI_logd("Respond CORE_RESET_RSP");
          nfc_hal_info.flag &= ~HAL_FLAG_W4_CORE_RESET_RSP;
          nfc_hal_info.flag |= HAL_FLAG_ALREADY_RESET;
/* START [19082300] Patch for supporting NCI v2.0 */
// [1. NCI Version Management]
          // gNciVersion : 0x10 : NCI1.0, 0x20 : NCI2.0
          if((NCI_LEN(pkt) == 0x03) && NCI_MT(pkt) == NCI_MT_RSP)
            gNciVersion = NCI_VER_1_0;
          else{
            gNciVersion = NCI_VER_2_0;

            memcpy(&fw->fw_ver, NCI_MF_INFO(pkt), NCI_MF_INFO_SIZE);
            hal_select_image_set_fw_version(pkt);
          }
/* END [19082300] Patch for supporting NCI v2.0 */
        } else if (NCI_OID(pkt) == NCI_CORE_INIT) {
          OSI_logd("Respond CORE_INIT_RSP");
          nfc_hal_info.flag &= ~HAL_FLAG_W4_CORE_INIT_RSP;
          nfc_hal_info.flag |= HAL_FLAG_ALREADY_INIT;
        }
        OSI_timer_stop(nfc_hal_info.nci_timer);
      }
      /* [201603] Single SKU */
      else if (NCI_GID(pkt) == NCI_GID_PROP) {
//START [NFC2631] separate the option.
        if (is_NeedtoCheckOption(pkt)) {
          // Set RF register version
          if (IS_DUAL_OPT_CHIPS(bl))
            nfc_hal_postinit_set_dual_opt(0, pkt);
          else
            nfc_hal_postinit_set_single_opt(0, pkt);
//END [NFC2631] separate the option.
#ifndef NFC_HAL_DO_NOT_USE_BOOTLOADER
          if (!(nfc_hal_info.flag & HAL_FLAG_FORCE_FW_UPDATE)) {
            if (nfc_fw_get_image(fw, bl->version[NFC_HAL_BL_VER_KEYINFO], false)) {
            // if (nfc_fw_force_update_check(fw))
            OSI_logd("NFC need to update!!");
            select_image_set_chip_code((char *)"");
#ifdef CONFIG_COLDRESET
              if(isSEN4_4_Bootloader()){
                msg->event = HAL_EVT_SEN4_4;
                nfc_hal_info.sen4_info.state = SEN4_FIRMWARE_DOWNLOAD;
                nfc_hal_state_switch(msg, HAL_STATE_SEN4);
                break;
              }
              else
#endif
              {
                device_set_mode(NFC_DEV_MODE_BOOTLOADER);
                nfc_hal_info.fw_info.state = FW_ENTER_UPDATE_MODE;
                nfc_hal_state_switch(msg, HAL_STATE_FW);
                break;
              }
              OSI_logd("Current F/W does not need to update!");
            }
          }
#endif
//START [NFC2631] separate the option.
          vs_common->state = VS_INIT;
//END [NFC2631] separate the option.
          nfc_hal_state_switch(msg, HAL_STATE_VS);
          break;
        }
      }
      /* [201603] End */

      util_nci_analyzer(pkt);
      nfc_data_callback(&msg->nci_packet);
      break;

    case HAL_EVT_COMPLETE:
    complete:
//START [NFC2631] separate the option.
      if (IS_DUAL_OPT_CHIPS(bl))
        nfc_hal_postinit_set_dual_opt(1, pkt);
      else
        nfc_hal_postinit_set_single_opt(1, pkt);
//END [NFC2631] separate the option.

      OSI_logd("HAL_EVT_COMPLETE : Send HAL_NFC_POST_INIT_CPLT_EVT(ok)");
      nfc_stack_cback(HAL_NFC_POST_INIT_CPLT_EVT, HAL_NFC_STATUS_OK);
#ifdef CONFIG_SEC_FACTORY
      nfc_hal_update_bl_version_property();
#endif
      break;
    case HAL_EVT_COMPLETE_FAILED:
      OSI_logd("HAL_EVT_COMPLETE_FAILED : Send HAL_NFC_POST_INIT_CPLT_EVT(failed)");
      nfc_stack_cback(HAL_NFC_POST_INIT_CPLT_EVT, HAL_NFC_STATUS_FAILED);
      break;

    /* START - VTS */
    case HAL_EVT_POWER_CYCLE:
      OSI_logt("HAL_EVT_POWER_CYCLE");
      device_sleep();
      device_close();
      OSI_logt("HAL state change to POWERCYCLE");
      nfc_hal_state_switch(msg, HAL_STATE_POWERCYCLE);
      break;
    /* END - VTS */

    case HAL_EVT_TERMINATE:
      // TODO: terminate
      break;
    default:
      break;
  }
}

/* START [H15052702] */
static void nfc_hal_fw_send_fw_status(unsigned char status) {
  tNFC_NCI_PKT fw_status;

  fw_status.oct0 = 0x6f;
  fw_status.oid = 0xFF;
  fw_status.len = 1;
  fw_status.payload[0] = status;
  OSI_loge("nfc_hal_fw_send_fw_status, status: 0x%02X", status);
  fw_update_state = status;
  nfc_data_callback(&fw_status);
}
static void nfc_hal_fw_timeout() {
  OSI_loge("FW Update fail!!");
  nfc_hal_fw_send_fw_status(FW_UPDATE_STATUS_ERROR);
}
/* END [H15052702] */

#ifdef CONFIG_SEC_FACTORY
static void nfc_hal_bl_status_property_update(char* string) {
  property_set("nfc.bl.version", string);
  OSI_logd("nfc.bl.version: %s", string);
}

static void nfc_hal_update_bl_version_property() {
  char bl_update_status[30];
  tNFC_HAL_FW_INFO *fw = &nfc_hal_info.fw_info;
  tNFC_HAL_FW_BL_INFO *bl = &fw->bl_info;

  sprintf(bl_update_status, "%X.%X.%X.%X", bl->version[0], bl->version[1], bl->version[2], bl->version[3]);
  nfc_hal_bl_status_property_update(bl_update_status);
}
#endif

void hal_vs_reset_rfreg_version(tNFC_HAL_VS_INFO_SINGLE_OPT *vs); //single
void hal_vs_reset_dual_opt_version(tNFC_HAL_VS_INFO_DUAL_OPT *vs);

/*================== hal_fw_sm subfunctions   =======================*/
void hal_fw_sm_FW_DATA_RSP(tNFC_HAL_FW_INFO *fw, tNFC_HAL_FW_IMAGE_INFO *img, tNFC_HAL_FW_BL_INFO *bl) {
  unsigned int len = 0x00;
  uint8_t param[64] = {0x00};

  if (img->cur == img->rawDataLen) {
      // complete
      nfc_fw_send_cmd(FW_CMD_COMPLETE_UPDATE_MODE, NULL, 0);
      fw->state = FW_W4_COMPLETE_RSP;
  } else if (img->cur < (unsigned int)((fw->target_sector + 1) * bl->sector_size)) {
      // next data
      len = nfc_fw_cal_next_frame_length(fw, FW_DATA_PAYLOAD_MAX);
      img->cur += nfc_fw_send_data(img->rawData + img->cur, len);
  } else {
      // next sector
      fw->target_sector++;
      TO_LITTLE_ARRY(param, bl->base_address + (fw->target_sector * bl->sector_size), 4);

#ifdef CONFIG_SECURE_BL
      if ((bl->version[0] >= SNFC_SEN6) && (nfc_hal_info.cfg.secure_bl == 1)) {
        len = nfc_fw_get_next_mdc(img, &param[4]);
        OSI_logd("sector & mdc update");
        nfc_fw_send_cmd(FW_CMD_UPDATE_SECT, param, 4 + len);
      }
      else
#endif
      {
        OSI_logd("sector update");
        nfc_fw_send_cmd(FW_CMD_UPDATE_SECT, param, 4);
      }
      fw->state = FW_W4_UPDATE_SECT_RSP;

      OSI_logd("F/W Updating...%6d/%6d (%3.0f%%)", img->cur, img->rawDataLen,
                         ((double)img->cur / (double)img->rawDataLen * 100));
  }
}

void hal_fw_sm_FW_COMPLETE_RSP(tNFC_HAL_FW_INFO *fw, tNFC_HAL_FW_BL_INFO *bl) {
  nfc_fw_free_image(fw);

  if(isSEN4_4_Bootloader()){
      OSI_logd("T4T_RECOVERY_LOG :(%s)", t4t_recovery_error_log[t4t_recovery_error_type]);
      t4t_recovery_error_type = 0;
  }

  /* [201603] End */
  device_set_mode(NFC_DEV_MODE_OFF);
  device_set_mode(NFC_DEV_MODE_ON);
  // nfc_hal_fw_send_fw_status(FW_UPDATE_STATUS_COMPLETED);
  OSI_logd("Get RF clock source type from CFG file and send it!");

#ifdef CONFIG_SECURE_BL
  OSI_logd("Wait 70ms for firmware boot");
  usleep(70 * 1000);
#endif

  hal_nci_send_prop_fw_cfg(bl->product);
  fw->state = FW_W4_NCI_PROP_FW_CFG;
}

void hal_fw_sm_FW_PROP_FW_CFG(tNFC_HAL_MSG *msg,
                              tNFC_NCI_PKT *pkt,
                              tNFC_HAL_FW_INFO *fw,
                              tNFC_HAL_FW_BL_INFO *bl) {
  if (NCI_MT(pkt) != NCI_MT_RSP || NCI_GID(pkt) != NCI_GID_PROP ||
      NCI_OID(pkt) != NCI_PROP_FW_CFG) {
      OSI_logd("Not matched rsponse!! we expect NCI_PROP_FW_CFG_RSP");

      if(isSEN4_4_Bootloader())
        sen4_timeout(msg);
      else
        fw_force_update();
  } else {
      if (NCI_STATUS(pkt) != NCI_STATUS_OK &&
          NCI_STATUS(pkt) != NCI_STATUS_E_SYNTAX &&
          NCI_STATUS(pkt) != NCI_CLOCK_STATUS_SYNTAX_ERROR &&
          NCI_STATUS(pkt) != NCI_CLOCK_STATUS_MISMATCHED &&
          NCI_STATUS(pkt) != NCI_CLOCK_STATUS_FULL) {
          OSI_loge("Failed to config FW, status: %d", NCI_STATUS(pkt));
          return;
      } else {
          switch (NCI_STATUS(pkt)) {
              case NCI_STATUS_OK:
                  OSI_logd("RF clock setup success!!");
                  break;

              case NCI_STATUS_E_SYNTAX:
                  OSI_logd("This version of bootloader does not support FW_CFG!!");
                  OSI_logd("you should check your RF clock source by yourself");
                  nfc_hal_fw_send_fw_status(FW_UPDATE_STATUS_ERROR); /* [H15052702] */
                  break;

              case NCI_CLOCK_STATUS_SYNTAX_ERROR:
                  OSI_loge("Command Length Error!");
                  break;

              case NCI_CLOCK_STATUS_MISMATCHED:
                  OSI_loge("Clock Mismatch!");
                  break;

              case NCI_CLOCK_STATUS_FULL:
                  OSI_loge("Check the Clock Value. Clock Val = %d", pkt->payload[1]);
                  break;
          }
      }

      if (bl->product >= SNFC_N7) {
          if (NCI_STATUS(pkt) == NCI_CLOCK_STATUS_FULL) {
              nfc_hal_state_switch(msg, HAL_STATE_FW);
              fw_force_update();
              return;
          } else if (NCI_STATUS(pkt) == NCI_CLOCK_STATUS_MISMATCHED) {
              device_set_mode(NFC_DEV_MODE_OFF);
              device_set_mode(NFC_DEV_MODE_ON);

              nfc_hal_state_switch(msg, HAL_STATE_FW);
              fw->state = FW_W4_NCI_PROP_FW_CFG;
              hal_nci_send_prop_fw_cfg(bl->product);
              return;
          }

          if ((nfc_hal_info.flag & HAL_FLAG_CLK_SET) ||
             ((nfc_hal_info.flag & HAL_FLAG_FORCE_FW_UPDATE) &&
             !(nfc_hal_info.flag & (HAL_FLAG_W4_CORE_RESET_RSP |
               HAL_FLAG_W4_CORE_INIT_RSP)))) {
              msg->event = HAL_EVT_COMPLETE;
              nfc_hal_state_switch(msg, HAL_STATE_OPEN);
              nfc_hal_info.flag &= ~HAL_FLAG_CLK_SET;
          } else {
#ifdef CONFIG_SECURE_BL
              device_set_mode(NFC_DEV_MODE_ON);
#endif
              hal_nci_send_reset();
              fw->state = FW_W4_NCI_RESET_RSP;
          }
          return;
      }

      if ((nfc_hal_info.flag & HAL_FLAG_FORCE_FW_UPDATE) &&
         !(nfc_hal_info.flag &
          (HAL_FLAG_W4_CORE_RESET_RSP |
           HAL_FLAG_W4_CORE_INIT_RSP))) {
           /* F/W is updated before sending CORE_RESET_CMD; go back to open sm*/
          msg->event = HAL_EVT_COMPLETE;
          nfc_hal_state_switch(msg, HAL_STATE_OPEN);
      } else {
          /* F/W is updated after sending CORE_RESET_CMD */
          hal_nci_send_reset();
          fw->state = FW_W4_NCI_RESET_RSP;
      }
  }
}

void hal_fw_sm_FW_NCI_RESET_RSP(tNFC_NCI_PKT *pkt,
                              tNFC_HAL_FW_INFO *fw) {
/* START [181106] Patch for supporting NCI v2.0 */
// [2. CORE_RESET Changes]
  if ( ( (NCI_LEN(pkt) == 0x03) &&
          (NCI_MT(pkt) != NCI_MT_RSP || NCI_GID(pkt) != NCI_GID_CORE ||
          NCI_OID(pkt) != NCI_CORE_RESET || NCI_STATUS(pkt) != NCI_STATUS_OK) ) ||
          ( (NCI_LEN(pkt) > 0x03) &&
          (NCI_MT(pkt) != NCI_MT_NTF || NCI_GID(pkt) != NCI_GID_CORE ||
          NCI_OID(pkt) != NCI_CORE_RESET) ) )
/* END [181106] Patch for supporting NCI v2.0 */
  {
      OSI_logd("Failed NCI CORE_RESET after F/W updating.");
      nfc_stack_cback(HAL_NFC_POST_INIT_CPLT_EVT, HAL_NFC_STATUS_FAILED);
  }
/* START [181106] Patch for supporting NCI v2.0 */
// [2. CORE_RESET Changes]
  else if (NCI_LEN(pkt) > 0x01)
/* END [181106] Patch for supporting NCI v2.0 */
  {
      OSI_logd("OK! NCI CORE_RESET after F/W updating.");
      nfc_hal_info.flag &= ~HAL_FLAG_W4_CORE_RESET_RSP;

      if (nfc_hal_info.flag &
          HAL_FLAG_W4_CORE_RESET_RSP) {
          /* F/W is updated after sending CORE_RESET_CMD */
          nfc_hal_info.state = HAL_STATE_POSTINIT;
          nfc_data_callback(pkt);
          return;
      }

      OSI_timer_stop(nfc_hal_info.nci_timer);
      fw->state = FW_W4_NCI_INIT_RSP;
      OSI_timer_start(nfc_hal_info.nci_timer, 1000,
      (tOSI_TIMER_CALLBACK)nci_init_timeout, NULL);
/* START [181106] Patch for supporting NCI v2.0 */
// [1. NCI Version Management]
// gNciVersion : 0x10 : NCI1.0, 0x20 : NCI2.0
      if((NCI_LEN(pkt) == 0x03) && NCI_MT(pkt) == NCI_MT_RSP)
          gNciVersion = NCI_VER_1_0;
      else
          gNciVersion = NCI_VER_2_0;
/* END [181106] Patch for supporting NCI v2.0 */

/* START [181106] Patch for supporting NCI v2.0 */
// [3. CORE_INIT Changes]
      if(gNciVersion == NCI_VER_2_0)
      {
          memcpy(&fw->fw_ver, NCI_MF_INFO(pkt), NCI_MF_INFO_SIZE);
          hal_select_image_set_fw_version(pkt);
      }

      nfc_data_callback(pkt);
      hal_nci_send_init(gNciVersion);
/* END [181106] Patch for supporting NCI v2.0 */
  }
}

void hal_fw_sm_FW_NCI_INIT_RSP(tNFC_HAL_MSG *msg,
                              tNFC_NCI_PKT *pkt,
                              tNFC_HAL_FW_INFO *fw,
                              tNFC_HAL_FW_BL_INFO *bl) {
  if (NCI_MT(pkt) != NCI_MT_RSP || NCI_GID(pkt) != NCI_GID_CORE ||
      NCI_OID(pkt) != NCI_CORE_INIT ||
      NCI_STATUS(pkt) != NCI_STATUS_OK) {
    OSI_logd("Failed NCI CORE_INIT after F/W updating.");
    nfc_stack_cback(HAL_NFC_POST_INIT_CPLT_EVT, HAL_NFC_STATUS_FAILED);
    return;
  }

  /* START [181106] Patch for supporting NCI v2.0 */
  // [3. CORE_INIT Changes]
  if(gNciVersion != NCI_VER_2_0)
  {
    memcpy(&fw->fw_ver, NCI_MF_INFO(pkt), NCI_MF_INFO_SIZE);
    hal_select_image_set_fw_version(pkt);
  }
  /* END [181106] Patch for supporting NCI v2.0 */
  nfc_hal_info.flag &= ~HAL_FLAG_W4_CORE_INIT_RSP;
  OSI_logd("OK! NCI CORE_INIT after F/W updating.");
  /* START [191227] Register version reset */
  OSI_logd("Reset rf version");
  if (IS_DUAL_OPT_CHIPS(bl)){
    tNFC_HAL_VS_INFO_DUAL_OPT *vs = &nfc_hal_info.vs_dual_opt_info;
    hal_vs_reset_dual_opt_version(vs);
    select_image_set_rf_version_dual_Opt(vs->rfreg_version,
        DUAL_RFREG_VERSION_SIZE - 2);  // User 6 bytes  for chip_rf_version
    select_image_set_sw_opt_version_dual_Opt(vs->swreg_version,
        DUAL_SWREG_VERSION_SIZE - 2);  // User 6 bytes  for chip_sw_opt_version
  }
  else{
    tNFC_HAL_VS_INFO_SINGLE_OPT *vs = &nfc_hal_info.vs_single_opt_info;
    hal_vs_reset_rfreg_version(vs);
    select_image_set_rf_version(vs->rfreg_version, RFREG_VERSION_SIZE - 2);
  }
  /* END [191227] Register version reset */
  fw->prop_feature = NCI_PROP_FEATURE_BYTE(pkt);
  nfc_data_callback(pkt);
  if (nfc_hal_info.flag &
      HAL_FLAG_W4_CORE_INIT_RSP) { /* F/W is updated after CORE_INIT_CMD
                                    */
    nfc_hal_info.state = HAL_STATE_POSTINIT;
    return;
  }

  /* F/W is updated after CORE_INIT_RSP */
  fw->state = (eNFC_HAL_FW_STATE)0;
  //START [NFC2631] separate the option.
  nfc_hal_info.vs_info_common.state = VS_INIT;
  //END [NFC2631] separate the option.
  nfc_hal_state_switch(msg, HAL_STATE_VS);
  return;
}
/*================== hal_fw_sm subfunctions   =======================*/


void nfc_hal_fw_sm(tNFC_HAL_MSG *msg) {
  tNFC_FW_PKT *fw_pkt = &msg->fw_packet;
  tNFC_NCI_PKT *pkt = &msg->nci_packet;
  tNFC_HAL_FW_INFO *fw = &nfc_hal_info.fw_info;
  tNFC_HAL_FW_IMAGE_INFO *img = &fw->image_info;
  tNFC_HAL_FW_BL_INFO *bl = &fw->bl_info;

  uint8_t param[64] = {0x00};
  unsigned int len;

  if (msg->event == HAL_EVT_CORE_INIT) {
      device_set_mode(NFC_DEV_MODE_BOOTLOADER);
      msg->event = HAL_EVT_READ;
  }

  switch (msg->event) {
    case HAL_EVT_READ:
      OSI_timer_stop(nfc_hal_info.nci_timer); /* [H16011102] */

      if (fw->state & FW_W4_FW_RSP) {
        OSI_timer_start(nfc_hal_info.nci_timer, 5000,
                        (tOSI_TIMER_CALLBACK)nfc_hal_fw_timeout,
                        NULL); /* [H16011102] */
        fw_read_payload(msg);
      }
      if (fw->state & FW_W4_NCI_RSP) {
        nci_read_payload(msg);
        util_nci_analyzer(pkt);
      }

      // responsed succeess?
      if(isSEN4_4_Bootloader()) {
        if ((fw->state & FW_W4_FW_RSP && fw_pkt->code & 0x10)!=0) {
             OSI_loge("coldreset triggerd in BL");
        }
      }

      if ((fw->state & FW_W4_FW_RSP && fw_pkt->code & 0x0F)!= FW_RET_SUCCESS) {
        OSI_loge(
            "F/W bootloader mode failed. FW state: %d, Return code: 0x%02X",
            fw->state, fw_pkt->code);
        /* [201603] Single SKU */
        nfc_fw_free_image(fw);
        nfc_hal_fw_send_fw_status(FW_UPDATE_STATUS_ERROR); /* [H15052702] */
        /* [201603] End */
        break;
      }

      switch ((uint32_t)fw->state) {
        case FW_ENTER_UPDATE_MODE:
          OSI_logd("FW_ENTER_UPDATE_MODE processing");
          /* [201603] Single SKU */
          if (img->binary != NULL) {
          /* [201603] End */

#ifdef CONFIG_SECURE_BL
            if ((bl->version[0] >= SNFC_SEN6) && (nfc_hal_info.cfg.secure_bl == 1)) {
              len = nfc_fw_get_secu_bl_cmd(img, param);
              nfc_fw_send_cmd(FW_CMD_ENTER_UPDATEMODE, param, len);
            }
            else
#endif
            {
              TO_LITTLE_ARRY(&param[0], img->hashCodeLen, 2);
              TO_LITTLE_ARRY(&param[2], img->signatureLen, 2);
              nfc_fw_send_cmd(FW_CMD_ENTER_UPDATEMODE, param, 4);
            }
            fw->state = FW_W4_ENTER_UPDATEMODE_RSP;
          } else {
            OSI_loge("Cannot get the FW image!");
            // TODO: error handle
          }
          break;

        case FW_W4_ENTER_UPDATEMODE_RSP:
          OSI_logd("Enter F/W Updating mode");
          nfc_hal_fw_send_fw_status(FW_UPDATE_STATUS_START); /* [H15052702] */
          OSI_logd("HASH check...");
          nfc_fw_send_data(img->hashCode, img->hashCodeLen);
          fw->state = FW_W4_HASH_DATA_RSP;
          break;

        case FW_W4_HASH_DATA_RSP:
          OSI_logd("HASH checking is succeed");
          OSI_logd("signature check...");
          nfc_fw_send_data(img->signature, img->signatureLen);
          fw->state = FW_W4_SIGN_DATA_RSP;
          break;

        case FW_W4_SIGN_DATA_RSP:
          OSI_logd("signature checking is succeed");
          img->cur = 0;
          fw->target_sector = 0;
          TO_LITTLE_ARRY(param, bl->base_address, 4);

#ifdef CONFIG_SECURE_BL
          if ((bl->version[0] >= SNFC_SEN6) && (nfc_hal_info.cfg.secure_bl == 1)) {
            len = nfc_fw_get_next_mdc(img, &param[4]);
            OSI_logd("sector & mdc update");
            nfc_fw_send_cmd(FW_CMD_UPDATE_SECT, param, 4 + len);
          }
          else
#endif
          {
            OSI_logd("sector update");
            nfc_fw_send_cmd(FW_CMD_UPDATE_SECT, param, 4);
          }
          fw->state = FW_W4_UPDATE_SECT_RSP;
          break;

        case FW_W4_UPDATE_SECT_RSP:
          OSI_logd("%d sector is selected", fw->target_sector);
          len = nfc_fw_cal_next_frame_length(fw, FW_DATA_PAYLOAD_MAX);
          img->cur += nfc_fw_send_data(img->rawData + img->cur, len);
          fw->state = FW_W4_FW_DATA_RSP;
          break;

        case FW_W4_FW_DATA_RSP:
          OSI_logd("FW_W4_FW_DATA_RSP processing");
          hal_fw_sm_FW_DATA_RSP(fw, img, bl);
          break;

        case FW_W4_COMPLETE_RSP:
          OSI_logd("F/W Update complete");
          hal_fw_sm_FW_COMPLETE_RSP(fw, bl);
          break;

        case FW_W4_NCI_PROP_FW_CFG:
          OSI_logd("FW_W4_NCI_PROP_FW_CFG processing");
          hal_fw_sm_FW_PROP_FW_CFG(msg, pkt, fw, bl);
          break;

        case FW_W4_NCI_RESET_RSP:
          OSI_logd("FW_W4_NCI_RESET_RSP processing");
          hal_fw_sm_FW_NCI_RESET_RSP(pkt, fw);
          break;

        case FW_W4_NCI_INIT_RSP:
          OSI_logd("FW_W4_NCI_INIT_RSP processing");
          hal_fw_sm_FW_NCI_INIT_RSP(msg, pkt, fw, bl);
          break;
      }
      break;
    default:
      OSI_loge("Unexpected event [%d]", msg->event);
      break;
  }
}

/////////VS State machine for setting feature///////////
void nfc_check_vs_feature_setting(tNFC_HAL_MSG* msg){
  tNFC_HAL_VS_INFO_COMMON *vs = &nfc_hal_info.vs_info_common;
  int mifare_gen_feature = 0;
  OSI_logd("Check the Vendor Specific features. feature value: %x", nfc_hal_info.fw_info.prop_feature);

  if (!get_config_int("LEGACY_MIFARE_READER", &mifare_gen_feature))
    mifare_gen_feature = NCI_PROP_FEATURE_MF_LEG_EN;

  OSI_logd("Current Mifare Legacy mode(1-legacy, 0-generic) : %d", mifare_gen_feature);

  if( ( nfc_hal_info.fw_info.prop_feature & NCI_PROP_FEATURE_MF_GEN_SUPPORT ) &&
      ( mifare_gen_feature != NCI_PROP_FEATURE_MF_LEG_EN ) ){
    uint8_t gen_en = 1;
    vs->state = VS_SET_PROP_FEATURE;
    nfc_hal_info.state = HAL_STATE_VS;
    OSI_logd("Change the MF stack from legacy to Generic.");
    hal_vs_nci_send(NCI_PROP_SET_MF_STACK_OID , &gen_en, 1);
  }else{
    //if there are no features to set up
    OSI_logd("Vendor Specific is complete.");
    msg->event = HAL_EVT_COMPLETE;
    nfc_hal_state_switch(msg, HAL_STATE_POSTINIT);
  }
}

void nfc_hal_vs_feature_setting_sm(tNFC_HAL_MSG* msg){
  tNFC_NCI_PKT *pkt = &msg->nci_packet;

  if (NCI_STATUS(pkt) != NCI_STATUS_OK || NCI_MT(pkt) != NCI_MT_RSP ||
    NCI_GID(pkt) != NCI_GID_PROP || NCI_OID(pkt) != NCI_PROP_SET_MF_STACK_OID){
    OSI_logd("fail to set mf stack because of abnormal msg.");
  }else {
  //if there are no features to set up
    OSI_logd("Vendor Specific is complete.");
    msg->event = HAL_EVT_COMPLETE;
    nfc_hal_state_switch(msg, HAL_STATE_POSTINIT);
  }
}

void vs_work_around()
{
  /* Workaround: Initialization flash of LMRT
   * TODO: Only for version 2.2.4
   */
  if (fw_update_state == FW_UPDATE_STATUS_START)
    nfc_hal_fw_send_fw_status(FW_UPDATE_STATUS_ERROR);

  hal_nci_send_clearLmrt();
  /* End WA */
}

//START [NFC2631] separate the option.
void nfc_hal_vs_single_opt_sm(tNFC_HAL_MSG* msg) {
  tNFC_HAL_VS_INFO_SINGLE_OPT* vs = &nfc_hal_info.vs_single_opt_info;
  tNFC_NCI_PKT *pkt = &msg->nci_packet;
  uint8_t check_sum[2];
  /* START [20150604] RF Rewrite */
  static int count = 0;
  /* END [20150604] RF Rewrite */

  switch (vs->state) {
    case VS_SINGLE_INIT:
      vs->rfregid = 0;
      /* [201603] Single SKU */
      // Remove code
      vs->check_sum = 0;
      /* [201603] End */
      if (!hal_vs_check_rfreg_update(vs)) {
        OSI_logd("Do not need to update RF registers.");
        vs_work_around();
        vs->state = VS_SINGLE_W4_COMPLETE;
        break;
      }

      OSI_logd("Start setting RF register!!");
      hal_vs_nci_send(NCI_PROP_START_RFREG, NULL, 0);
      vs->state = VS_SINGLE_W4_START_RFREG_RSP;
      break;

    case VS_SINGLE_W4_START_RFREG_RSP:
      if (NCI_MT(pkt) != NCI_MT_RSP || NCI_GID(pkt) != NCI_GID_PROP ||
                         NCI_OID(pkt) != NCI_PROP_START_RFREG ||
                         NCI_STATUS(pkt) != NCI_STATUS_OK) {
        OSI_loge("Failed to start RF register!");
        vs_work_around();
        vs->state = VS_SINGLE_W4_COMPLETE;
        break;
      }
      if (hal_vs_rfreg_update(vs)) { //first rfreg id update
        vs->state = VS_SINGLE_W4_FILE_RFREG_RSP;
      }
      else {
        OSI_loge("Failed to set RF reg id: %d!", vs->rfregid - 1);
        hal_vs_nci_send(NCI_PROP_STOP_RFREG, NULL, 0);
        vs->state = VS_SINGLE_W4_STOP_RFREG_RSP;
      }
      break;

    case VS_SINGLE_W4_FILE_RFREG_RSP:
      if (NCI_MT(pkt) != NCI_MT_RSP || NCI_GID(pkt) != NCI_GID_PROP ||
                         NCI_OID(pkt) != NCI_PROP_SET_RFREG ||
                         NCI_STATUS(pkt) != NCI_STATUS_OK) {
        if (NCI_OID(pkt) != NCI_PROP_START_RFREG) {
          OSI_loge("Failed to set RF reg id: %d!", vs->rfregid - 1);
          hal_vs_nci_send(NCI_PROP_STOP_RFREG, NULL, 0);
          vs->state = VS_SINGLE_W4_STOP_RFREG_RSP;
          break;
        }
      }

      if (hal_vs_rfreg_update(vs))  // is continue?
        break;

      OSI_logd("Set RF register version");
      hal_vs_nci_send(NCI_PROP_SET_RFREG_VER, vs->rfreg_version, 8);
      vs->state = VS_SINGLE_W4_SET_RFREG_VER_RSP;
      break;

    case VS_SINGLE_W4_SET_RFREG_VER_RSP:
      if (NCI_MT(pkt) != NCI_MT_RSP || NCI_GID(pkt) != NCI_GID_PROP ||
                         NCI_OID(pkt) != NCI_PROP_SET_RFREG_VER ||
                         NCI_STATUS(pkt) != NCI_STATUS_OK) {
        OSI_loge("Failed to set RF version!");
      }

      OSI_logd("Stop setting RF register!");
      OSI_logd("RF register check sum is 0x%04X", vs->check_sum & 0xFFFF);
      TO_LITTLE_ARRY(check_sum, vs->check_sum & 0xFFFF, 2);
      hal_vs_nci_send(NCI_PROP_STOP_RFREG, check_sum, 2);
      vs->state = VS_SINGLE_W4_STOP_RFREG_RSP;
      break;

    case VS_SINGLE_W4_STOP_RFREG_RSP:
    /* START [20150604] RF Rewrite */
      if (NCI_STATUS(pkt) != NCI_STATUS_OK || NCI_MT(pkt) != NCI_MT_RSP ||
                             NCI_GID(pkt) != NCI_GID_PROP || NCI_OID(pkt) != NCI_PROP_STOP_RFREG)
    /* END [20150604] RF Rewrite */
    {
      OSI_loge("Failed to stop RF register!");
      /* START [20150604] RF Rewrite */
      if (count < 2) {
        vs->rfregid = 0;
        vs->check_sum = 0;
        OSI_logd("Restart setting RF register!!");
        hal_vs_nci_send(NCI_PROP_START_RFREG, NULL, 0);
        vs->state = VS_SINGLE_W4_START_RFREG_RSP;
        count++;
        break;
      }
      /* END [20150604] RF Rewrite */

      } else {
        OSI_logd("Success RF register set!!");
        if (fw_update_state == FW_UPDATE_STATUS_START)
          nfc_hal_fw_send_fw_status(FW_UPDATE_STATUS_COMPLETED);
      }
        /* end from rf register file */
      vs_work_around();
      vs->state = VS_SINGLE_W4_COMPLETE;
      break;

    case VS_SINGLE_W4_COMPLETE:
        nfc_check_vs_feature_setting(msg);
        break;
    default:
      OSI_loge("Unexpected event [%d]", msg->event);
        break;
  }

}



static const char* option_state_to_string(eNFC_HAL_VS_STATE_DUAL_OPT state) {
  switch ((uint32_t)state) {
    case VS_DUAL_W4_START_REG_RSP:
      return "start rf reg";
    case VS_DUAL_W4_STOP_REG_RSP:
      return "stop rf reg";
    case VS_DUAL_W4_FILE_REG_RSP:
      return "set rf reg id";
  }
  return "Unknown";
}

static void init_Dual_opt_option() {

  tNFC_HAL_VS_INFO_DUAL_OPT *vs = &nfc_hal_info.vs_dual_opt_info;
  vs->rf_reg_hdr.bytes_already_sent_at_prev = 0;
  vs->sw_reg_hdr.bytes_already_sent_at_prev = 0;

  vs->rf_reg_hdr.reg_id = 0;
  vs->sw_reg_hdr.reg_id = 0;

  vs->rf_reg_hdr.nxt = &vs->sw_reg_hdr;
  vs->sw_reg_hdr.nxt = NULL;
  vs->cur_reg_hdr = &vs->rf_reg_hdr;

  vs->check_sum = 0;
  vs->total_regid = 0;
}


static bool process_option_cmds(bool isOk, tNFC_HAL_VS_INFO_DUAL_OPT *vs , int* count) {
  uint8_t check_sum[2];
  bool is_goToWorkAround = false;
  uint8_t sub_oid ;

  switch ((uint32_t)vs->state) {
    case VS_DUAL_W4_START_REG_RSP:
      if (isOk == false) {
        is_goToWorkAround = true;
        OSI_loge("Failed to %s!", option_state_to_string(vs->state));
        break;
      }

      if (hal_vs_reg_update_dual_Opt(vs, NCI_PROP_OPTION_SUB_OID_SET_OPTION)) { //first rfreg id update
        vs->state = VS_DUAL_W4_FILE_REG_RSP;
      }
      else {
        sub_oid = NCI_PROP_OPTION_SUB_OID_STOP_UPDATE;
        OSI_loge("Failed to set reg id: %d!", vs->total_regid - 1);
        hal_vs_nci_send(NCI_PROP_DUAL_OPTION_OID, &sub_oid, 1);
        vs->state = VS_DUAL_W4_STOP_REG_RSP; //;
      }
      break;
    case VS_DUAL_W4_STOP_REG_RSP:
      if (isOk == false) {
    /* START [20150604] RF Rewrite */
        if ((*count) < 2) {
          init_Dual_opt_option();
          sub_oid = NCI_PROP_OPTION_SUB_OID_START_UPDATE;
          OSI_logd("Restart setting register!!");
          hal_vs_nci_send(NCI_PROP_DUAL_OPTION_OID, &sub_oid, 1);
          vs->state = VS_DUAL_W4_START_REG_RSP;
          (*count)++;
        } else
          is_goToWorkAround = true;
     /* END [20150604] RF Rewrite */
      } else {
#ifdef CONFIG_COLDRESET
        load_t4t_file_length();
        bool needToRecoverT4T = (T4T_PROP_DATA_LENGTH[1] != 0);
        if(checkT4TrecoverySkip()) {
          if(needToRecoverT4T) {
            OSI_logd("Recover T4T data!");
            tNFC_HAL_MSG *msg = sen4_msg;
            msg->event = HAL_EVT_SEN4_4;
            nfc_hal_info.sen4_info.state = SEN4_T4T_RECOVERY_STEP_1;
            nfc_hal_state_switch(msg, HAL_STATE_SEN4);
            break;
          } else {
            OSI_loge("skip T4T Recover process t4t_data_length file is broken");
          }
        }
#endif
        OSI_logd("Success register set!!");
        if (fw_update_state == FW_UPDATE_STATUS_START)
          nfc_hal_fw_send_fw_status(FW_UPDATE_STATUS_COMPLETED);
        vs->state = VS_DUAL_W4_FINISH_UPDATE;
      }
      break;

///Set RF Reg
    case VS_DUAL_W4_FILE_REG_RSP:
      if (isOk == false) {
        sub_oid = NCI_PROP_OPTION_SUB_OID_STOP_UPDATE;
        OSI_loge("Failed to set reg id: %d!", vs->total_regid - 1);
        hal_vs_nci_send(NCI_PROP_DUAL_OPTION_OID, &sub_oid, 1);
        vs->state = VS_DUAL_W4_STOP_REG_RSP; //VS_W4_STOP_RFREG_RSP;
        OSI_loge("Failed to set reg id: %d!", vs->total_regid - 1);
        break;
      }

      if (hal_vs_reg_update_dual_Opt(vs, NCI_PROP_OPTION_SUB_OID_SET_OPTION));
      else {
        uint8_t data[20];
        OSI_logd("Stop setting  register!");
        OSI_logd("register check sum is 0x%04X", vs->check_sum & 0xFFFF);
        TO_LITTLE_ARRY(check_sum, vs->check_sum & 0xFFFF, 2);

        sub_oid = NCI_PROP_OPTION_SUB_OID_STOP_UPDATE;
        data[0] = sub_oid;
        memcpy((uint8_t *)&data[1], check_sum, sizeof(check_sum));
        hal_vs_nci_send(NCI_PROP_DUAL_OPTION_OID, data, sizeof(check_sum) + 1);
        vs->state = VS_DUAL_W4_STOP_REG_RSP; //;
      }

      break;
  }
  return is_goToWorkAround;

}

void nfc_hal_vs_dual_opt_sm(tNFC_HAL_MSG *msg) {
  tNFC_HAL_VS_INFO_DUAL_OPT *vs = &nfc_hal_info.vs_dual_opt_info;
  tNFC_NCI_PKT *pkt = &msg->nci_packet;
  bool is_gotoWorkaround = false;
  bool is_update = false;
  static int count = 0;
#ifdef CONFIG_COLDRESET
  sen4_msg = msg;//for sen4_sm function parameter
#endif
  switch ((uint32_t)vs->state) {
    case VS_DUAL_INIT:
      /* [201603] Single SKU */
      init_Dual_opt_option();
      count = 0;
      is_update = hal_vs_check_reg_update_dual_Opt(vs);
      if (is_update == true) {
        uint8_t sub_oid = NCI_PROP_OPTION_SUB_OID_START_UPDATE;
        OSI_logd("Start setting register!!");
        hal_vs_nci_send(NCI_PROP_DUAL_OPTION_OID, &sub_oid, 1);
        vs->state = VS_DUAL_W4_START_REG_RSP;
      } else {
        OSI_logd("finish to configure options.");
        vs_work_around();
        vs->state = VS_DUAL_W4_COMPLETE;
      }
      break;

    case VS_DUAL_W4_START_REG_RSP:
    case VS_DUAL_W4_STOP_REG_RSP:
    case VS_DUAL_W4_FILE_REG_RSP:
      if (NCI_MT(pkt) != NCI_MT_RSP || NCI_GID(pkt) != NCI_GID_PROP ||
                         NCI_OID(pkt) != NCI_PROP_DUAL_OPTION_OID ||
                         NCI_STATUS(pkt) != NCI_STATUS_OK) {
        is_gotoWorkaround = process_option_cmds(false, vs, &count);
      }
      else{
        is_gotoWorkaround = process_option_cmds(true, vs, &count);
      }

      if( is_gotoWorkaround || vs->state == VS_DUAL_W4_FINISH_UPDATE) {
        vs_work_around();
        vs->state = VS_DUAL_W4_COMPLETE;
      }
      break;

    case VS_DUAL_W4_COMPLETE:
      nfc_vs_dual_sw_model_update(vs->sw_reg_binary);
      if (vs->rf_reg_binary != NULL) free(vs->rf_reg_binary);
      if (vs->sw_reg_binary != NULL) free(vs->sw_reg_binary);

      nfc_check_vs_feature_setting(msg);
      break;
    default:
      OSI_loge("Unexpected event [%d]", msg->event);
      break;
  }

}
void nfc_hal_vs_sm(tNFC_HAL_MSG *msg) {
  tNFC_HAL_VS_INFO_COMMON *vs = &nfc_hal_info.vs_info_common;
  tNFC_HAL_FW_BL_INFO *bl = &nfc_hal_info.fw_info.bl_info;
  tNFC_NCI_PKT *pkt = &msg->nci_packet;

  if (msg->event != HAL_EVT_READ){
    OSI_loge("Unexpected event [%d]", msg->event);
    OSI_loge("Unexpected event name[%s]", event_to_string(msg->event));
    return;
  }
#ifdef CONFIG_COLDRESET
  OSI_logd("bl_version10 = %x", bl->version[0]);
  if(isSEN4_4_Bootloader())
    if (NCI_MT(pkt) == NCI_MT_NTF && NCI_GID(pkt) == NCI_GID_PROP && NCI_PAYLOAD(pkt)[0] == 0x15){
      nfc_data_callback(&msg->nci_packet);
      OSI_loge("coldreset ntf received, callback into stack");//Can't transceive coldreset ntf to stack after T4T_EMUL recovery sequence. vs_sm doesn't processing 6F 3F xx
    }
#endif
  if (vs->state != VS_INIT) {
    nci_read_payload(msg);
    util_nci_analyzer(pkt);
  }

  if (vs->state == VS_INIT) {
    if (IS_DUAL_OPT_CHIPS(bl)) {
      tNFC_HAL_VS_INFO_DUAL_OPT* vs_dual_opt = &nfc_hal_info.vs_dual_opt_info;
      vs->state = VS_DUAL_W4_WORKING;
      vs_dual_opt->state = VS_DUAL_INIT;
      nfc_hal_vs_dual_opt_sm(msg);
    } else {
      tNFC_HAL_VS_INFO_SINGLE_OPT* vs_single_opt = &nfc_hal_info.vs_single_opt_info;
      vs->state = VS_SINGLE_W4_WORKING;
      vs_single_opt->state = VS_SINGLE_INIT;
      nfc_hal_vs_single_opt_sm(msg);
    }

  } else if (vs->state == VS_SINGLE_W4_WORKING) {
    nfc_hal_vs_single_opt_sm(msg);
  } else if (vs->state == VS_DUAL_W4_WORKING) {
    nfc_hal_vs_dual_opt_sm(msg);
  } else if (vs->state == VS_SET_PROP_FEATURE ) {
    nfc_hal_vs_feature_setting_sm(msg);
  }

}
//END [NFC2631] separate the option.

void nfc_hal_service_sm(tNFC_HAL_MSG *msg) {
  tNFC_NCI_PKT *pkt = &msg->nci_packet;
  /* START [H16031401] */
  nfc_hal_info.msg_event = msg->event;
  /* END [H16031401] */

  switch (msg->event) {
    /* START - VTS */
    case HAL_EVT_CORE_INIT:
//START [NFC2631] separate the option.
      nfc_hal_info.vs_info_common.state = VS_INIT;
//END [NFC2631] separate the option.
      nfc_hal_state_switch(msg, HAL_STATE_VS);
      break;
    /* END - VTS */
    case HAL_EVT_WRITE:
      if (nfc_hal_prehandler(pkt)) hal_nci_send(pkt);
      break;
    case HAL_EVT_READ:
      nci_read_payload(msg);
      util_nci_analyzer(pkt);
      hal_update_sleep_timer();
      if (nfc_hal_prehandler(pkt)) nfc_data_callback(pkt);
      break;
    case HAL_EVT_CONTROL_GRANTED:
      nfc_hal_state_switch(msg, HAL_STATE_GRANTED);
      break;
    case HAL_EVT_TERMINATE:
      // TODO: terminate
      break;
    default:
      break;
  }
}

static void nfc_hal_grant_finish(void) {
  nfc_stack_cback(HAL_NFC_RELEASE_CONTROL_EVT, HAL_NFC_STATUS_OK);
  nfc_hal_info.state = HAL_STATE_SERVICE;
  nfc_hal_info.grant_cback = NULL;
}

void nfc_hal_grant_sm(tNFC_HAL_MSG *msg) {
  tNFC_NCI_PKT *pkt = &msg->nci_packet;
  uint8_t cback_ret = HAL_GRANT_FINISH;

  /* Granted mode is not need to SLEEP.
   * hal should pend granted mode just few time */
  switch (msg->event) {
    case HAL_EVT_READ:
      nci_read_payload(msg);
      util_nci_analyzer(pkt);
      cback_ret = nfc_hal_info.grant_cback(pkt);
      if (cback_ret == HAL_GRANT_FINISH) nfc_hal_grant_finish();

      if (cback_ret != HAL_GRANT_SEND_NEXT) break;

    [[fallthrough]];
    case HAL_EVT_CONTROL_GRANTED:
      pkt = (tNFC_NCI_PKT *)OSI_queue_get(nfc_hal_info.nci_q);
      if (pkt) {
        // TODO: Should CLF respond?
        hal_nci_send(pkt);
        OSI_mem_free((tOSI_MEM_HANDLER)pkt);
      } else
        nfc_hal_grant_finish();

      break;

    case HAL_EVT_WRITE:
      OSI_loge("HAL is in granted mode!");
      break;
  }
}
/* START - VTS */
void nfc_hal_power_sm(tNFC_HAL_MSG *msg) {
  switch (msg->event) {
    case HAL_EVT_POWER_CYCLE:
      // have to do is hal open
      OSI_logt("HAL_EVT_POWER_CYCLE");
      // nfc_hal_init();

      if (device_open()) return;

      msg->event = HAL_EVT_OPEN;
      nfc_hal_state_switch(msg, HAL_STATE_OPEN);
      break;
    default:
      break;
  }
}
/* END - VTS */

/*================== hal_sen4_sm subfunctions   =======================*/
void hal_sen4_sm_SEN4_OPEN(tNFC_HAL_MSG *msg) {
  OSI_logd("hal_sen4_sm_SEN4_OPEN()");
  if(msg->event == HAL_EVT_SEN4_4){
      nfc_fw_send_cmd(FW_CMD_DISABLE_COMBO_COLDRESET, NULL, 0);
  }
  else if(msg->event == HAL_EVT_READ){
      fw_read_payload(msg);
      device_set_mode(NFC_DEV_MODE_ON);
      nfc_hal_info.state = HAL_STATE_FW;
      nfc_hal_info.fw_info.state = FW_W4_NCI_PROP_FW_CFG;
      nfc_hal_info.flag |= HAL_FLAG_CLK_SET;
      /* Clock Rewrite support to N7. */
      hal_nci_send_prop_fw_cfg(p_bl->product);
      OSI_timer_start(nfc_hal_info.nci_timer, 1000,
          (tOSI_TIMER_CALLBACK)fw_force_update, NULL);
  }
}

void hal_sen4_sm_SEN4_FIRMWARE_DOWNLOAD(tNFC_HAL_MSG *msg) {
  uint8_t data[] = {0,};// get prop command

  if(p_bl->product==SNFC_SN4V && p_bl->version[3]>=0x0B){
    OSI_logd("SN4V FIRMWARE_DOWNLOAD by using SEN4 sequence");
    msg->event = HAL_EVT_SEN4_4;
    nfc_hal_info.sen4_info.state = SEN4_DISABLE_COMBORESET_FOR_FIRMWARE_DOWNLOAD;
    nfc_hal_state_switch(msg, HAL_STATE_SEN4);
    return;
  }

  OSI_logd("hal_sen4_sm_SEN4_FIRMWARE_DOWNLOAD()");
  if(msg->event == HAL_EVT_SEN4_4) {
      data[0] = 0x01; // 0x01 : prop cmd(get t4t data)
      hal_vs_nci_send( NCI_PROP_T4T_RECOVER , data , sizeof(data) );
      OSI_timer_start(nfc_hal_info.nci_timer, 1000,
          (tOSI_TIMER_CALLBACK)sen4_timeout, msg);
      OSI_logd("set FW mode for T4T2 ");
      t4t_recovery_error_type = T4T_RECOVERY_SENDED;
  } else if(msg->event == HAL_EVT_READ) {
      t4t_recovery_error_type = T4T_RECOVERY_RECEIVED;
      nci_read_payload(msg);
      util_nci_analyzer(pkt);
      bool isRecoverRSP = (NCI_GID(&msg->nci_packet) == NCI_GID_PROP && NCI_MT(&msg->nci_packet) == NCI_MT_RSP && NCI_OID(&msg->nci_packet) == NCI_PROP_T4T_RECOVER);
      bool isBigdataNTF = (NCI_GID(&msg->nci_packet) == NCI_GID_PROP && NCI_MT(&msg->nci_packet) == NCI_MT_NTF && NCI_OID(&msg->nci_packet)==0x3F);

      if(isBigdataNTF) {
        t4t_recovery_error_type = T4T_RECOVERY_ERROR_TYPE_BIGDATA;
        OSI_logd("[BIGDATA] Send Bootloader disable comboreset command");
        sen4_timeout(msg);
        return;
      } else if(isRecoverRSP && NCI_PAYLOAD(&msg->nci_packet)[0] != NFC_STATUS_OK) { // Failed RSP
          t4t_recovery_error_type = T4T_RECOVERY_ERROR_TYPE_NOT_SUPPORT_VERSION;
          T4T_PROP_SEND_STEP = 0;
          OSI_logd("T4T recover command not support chip, go to Firmware download");
          msg->event = HAL_EVT_SEN4_4;
          nfc_hal_info.sen4_info.state = SEN4_DISABLE_COMBORESET_FOR_FIRMWARE_DOWNLOAD;
          nfc_hal_state_switch(msg, HAL_STATE_SEN4);
          return;
      }

      if(T4T_PROP_SEND_STEP > 0 && T4T_PROP_SEND_STEP < 4){
          memcpy(p_t4t_prop_data_arr[T4T_PROP_SEND_STEP]+2,msg->nci_packet.payload, msg->nci_packet.len);
          retry_store_t4t_data(T4T_PROP_SEND_STEP);
          T4T_PROP_DATA_LENGTH[T4T_PROP_SEND_STEP] = msg->nci_packet.len;
      }
      T4T_PROP_SEND_STEP++;

      if(T4T_PROP_SEND_STEP > 3) {
          retry_store_t4t_data_length();
          msg->event = HAL_EVT_COMPLETE;
          T4T_PROP_SEND_STEP = 0;
          nfc_hal_state_switch(msg, HAL_STATE_SEN4);
      }
  } else if(msg->event == HAL_EVT_COMPLETE) {
      if(p_bl->version[3] == 0x03) {
          msg->event = HAL_EVT_READ;
          device_set_mode(NFC_DEV_MODE_BOOTLOADER);
          nfc_hal_info.fw_info.state = FW_ENTER_UPDATE_MODE;
          nfc_hal_state_switch(msg, HAL_STATE_FW);
      } else {
          msg->event = HAL_EVT_SEN4_4;
          nfc_hal_info.sen4_info.state = SEN4_DISABLE_COMBORESET_FOR_FIRMWARE_DOWNLOAD;
          nfc_hal_state_switch(msg, HAL_STATE_SEN4);
      }
  }
}

void hal_sen4_sm_SEN4_T4T_RECOVERY_REQ(tNFC_HAL_MSG *msg) {
  uint8_t data[] = {0,};// get prop command
  OSI_logd("hal_sen4_sm_SEN4_T4T_RECOVERY");

  if(msg->event == HAL_EVT_SEN4_4){
      data[0] = 0x01; // 0x01 : prop cmd(get t4t data)
      device_set_mode(NFC_DEV_MODE_ON);
      t4t_recovery_error_type = T4T_RECOVERY_SENDED;
      hal_vs_nci_send( NCI_PROP_T4T_RECOVER , data , sizeof(data) );
      OSI_timer_start(nfc_hal_info.nci_timer, 1000,
                      (tOSI_TIMER_CALLBACK)fw_force_update, NULL);
      OSI_logd("set FW mode for T4T2 ");
  }
  if(msg->event == HAL_EVT_READ){
      nci_read_payload(msg);
      util_nci_analyzer(pkt);
      t4t_recovery_error_type = T4T_RECOVERY_RECEIVED;
      bool isRecoverRSP = (NCI_GID(&msg->nci_packet) == NCI_GID_PROP && NCI_MT(&msg->nci_packet) == NCI_MT_RSP && NCI_OID(&msg->nci_packet) == NCI_PROP_T4T_RECOVER);
      bool isBigdataNTF = (NCI_GID(&msg->nci_packet) == NCI_GID_PROP && NCI_MT(&msg->nci_packet) == NCI_MT_NTF && NCI_OID(&msg->nci_packet)==0x3F);

      if(isBigdataNTF) {
          t4t_recovery_error_type = T4T_RECOVERY_ERROR_TYPE_BIGDATA;
          T4T_PROP_SEND_STEP = 0;
          OSI_logd("[BIGDATA] Send Bootloader disable comboreset command");
          sen4_timeout(msg);
          return;
      }
      else if(isRecoverRSP && NCI_PAYLOAD(&msg->nci_packet)[0] != NFC_STATUS_OK) {// Failed RSP
          t4t_recovery_error_type = T4T_RECOVERY_ERROR_TYPE_NOT_SUPPORT_VERSION;
          T4T_PROP_SEND_STEP = 0;
          OSI_logd("T4T recover command not support chip, go to Firmware download");
          msg->event = HAL_EVT_SEN4_4;
          nfc_hal_info.sen4_info.state = SEN4_DISABLE_COMBORESET_FOR_FW_FORCE_DOWNLOAD;
          nfc_hal_state_switch(msg, HAL_STATE_SEN4);
          return;
      }

      if(T4T_PROP_SEND_STEP > 0 && T4T_PROP_SEND_STEP < 4) {
          memcpy(p_t4t_prop_data_arr[T4T_PROP_SEND_STEP]+2,msg->nci_packet.payload, msg->nci_packet.len);
          retry_store_t4t_data(T4T_PROP_SEND_STEP);
          T4T_PROP_DATA_LENGTH[T4T_PROP_SEND_STEP] = msg->nci_packet.len;
      }

      T4T_PROP_SEND_STEP++;
      OSI_logd("SEN4_T4T_RECOVERY(): T4T_PROP_SEND_STEP:%d",T4T_PROP_SEND_STEP);
      if(T4T_PROP_SEND_STEP > 3) {
          retry_store_t4t_data_length();
          msg->event = HAL_EVT_SEN4_4;
          T4T_PROP_SEND_STEP = 0;
          nfc_hal_info.sen4_info.state = SEN4_DISABLE_COMBORESET_FOR_FW_FORCE_DOWNLOAD;
          nfc_hal_state_switch(msg, HAL_STATE_SEN4);
      }
  }
}

void hal_sen4_sm_SEN4_T4T_RECOVERY_NTF(tNFC_HAL_MSG *msg, uint8_t restore_step) {
  OSI_logd("hal_sen4_sm_SEN4_T4T_RECOVERY_NTF(): T4T_PROP_SEND_STEP:%d",restore_step);

  load_t4t_file(restore_step);
  if(msg->event == HAL_EVT_SEN4_4) {
      hal_vs_nci_send( NCI_PROP_T4T_RECOVER ,(uint8_t*) p_t4t_prop_data_arr[restore_step], T4T_PROP_DATA_SIZE[restore_step]);
  } else if(msg->event == HAL_EVT_READ){ // msg->event == HAL_EVT_READ
      nci_read_payload(msg);
      util_nci_analyzer(pkt);

      if( (restore_step == 0x01) || (restore_step == 0x02) )
      {
          msg->event = HAL_EVT_SEN4_4;

          if(restore_step == 0x01)
            nfc_hal_info.sen4_info.state = SEN4_T4T_RECOVERY_STEP_2;
          else
            nfc_hal_info.sen4_info.state = SEN4_T4T_RECOVERY_STEP_3;

          nfc_hal_state_switch(msg, HAL_STATE_SEN4);
      }
      else
      {
          OSI_logd("Success register set!!");
          clear_t4t_length_data_file();

          if (fw_update_state == FW_UPDATE_STATUS_START)
            nfc_hal_fw_send_fw_status(FW_UPDATE_STATUS_COMPLETED);

          tNFC_HAL_VS_INFO_DUAL_OPT* vs = &nfc_hal_info.vs_dual_opt_info;
          vs->state = VS_DUAL_W4_COMPLETE;
          nfc_hal_vs_dual_opt_sm(msg);
      }
  }
}
/*================== hal_sen4_sm subfunctions   =======================*/

void nfc_hal_sen4_sm(tNFC_HAL_MSG *msg) {
  tNFC_HAL_SEN4_INFO *sen4_info =  &nfc_hal_info.sen4_info;
  size_t ret;
  uint8_t restore_step = 0;
  uint8_t data[] = {0,};// get prop command
  OSI_logt("enter!");

  switch (sen4_info->state) {
    case SEN4_OPEN:
      OSI_logd("SEN4_OPEN");
      hal_sen4_sm_SEN4_OPEN(msg);
      break;

    case SEN4_FIRMWARE_DOWNLOAD:
      OSI_logd("SEN4_FIRMWARE_DOWNLOAD");
      hal_sen4_sm_SEN4_FIRMWARE_DOWNLOAD(msg);
      break;

    case SEN4_DISABLE_COMBORESET_FOR_FIRMWARE_DOWNLOAD:
      OSI_logd("SEN4_DISABLE_COMBORESET_FOR_FIRMWARE_DOWNLOAD");
      if(msg->event == HAL_EVT_SEN4_4)
        ret =  hal_vs_nci_send( NCI_PROP_DISABLE_COMBORESET , data , sizeof(data) );
      else if(msg->event == HAL_EVT_READ){ // msg->event == HAL_EVT_READ
        nci_read_payload(msg);
        util_nci_analyzer(pkt);
        msg->event = HAL_EVT_SEN4_4;
        nfc_hal_info.sen4_info.state = SEN4_RESEND_BOOT_CMD_FIRMWARD_DOWNLOAD;
        nfc_hal_state_switch(msg, HAL_STATE_SEN4);
      }
      break;
    case SEN4_RESEND_BOOT_CMD_FIRMWARD_DOWNLOAD:
      OSI_logd("SEN4_RESEND_BOOT_CMD_FIRMWARD_DOWNLOAD");
      if(msg->event == HAL_EVT_SEN4_4)
      {
        device_set_mode(NFC_DEV_MODE_BOOTLOADER);
        ret = nfc_fw_send_cmd(FW_CMD_GET_BOOTINFO, sen4_boot_command, sen4_boot_command_size);
      }
      else if(msg->event == HAL_EVT_READ){ // msg->event == HAL_EVT_READ
        fw_read_payload(msg);
        device_set_mode(NFC_DEV_MODE_BOOTLOADER);
        nfc_hal_info.fw_info.state = FW_ENTER_UPDATE_MODE;
        nfc_hal_state_switch(msg, HAL_STATE_FW);
      }
      break;
      //    case SEN4_DISABLE_COMBORESET_FOR_FORCE_DOWNLOAD:
      //      OSI_logd("SEN4_DISABLE_COMBORESET_FOR_FORCE_DOWNLOAD");

    case SEN4_FORCE_FIRMWARE_DOWNLOAD:
      OSI_logd("SEN4_FORCE_FIRMWARE_DOWNLOAD");
      if(msg->event == HAL_EVT_SEN4_4){
        ret = nfc_fw_send_cmd(FW_CMD_DISABLE_COMBO_COLDRESET, NULL, 0);
      } else if(msg->event == HAL_EVT_READ){ // msg->event == HAL_EVT_READ
        fw_read_payload(msg);
        msg->event = HAL_EVT_SEN4_4;
        if(p_bl->product==SNFC_SN4V && p_bl->version[3]>=0x0B){
          OSI_logd("SN4V FORCE_FIRMWARE_DOWNLOAD by using SEN4 sequence");
          device_set_mode(NFC_DEV_MODE_ON);
          nfc_hal_info.sen4_info.state = SEN4_DISABLE_COMBORESET_FOR_FW_FORCE_DOWNLOAD;
        }
        else{
          nfc_hal_info.sen4_info.state = SEN4_T4T_RECOVERY;
        }
        nfc_hal_state_switch(msg, HAL_STATE_SEN4);
      }
      break;

    case SEN4_T4T_RECOVERY:
      OSI_logd("SEN4_T4T_RECOVERY Request");
      hal_sen4_sm_SEN4_T4T_RECOVERY_REQ(msg);
      break;


    case SEN4_DISABLE_COMBORESET_FOR_FW_FORCE_DOWNLOAD:
      OSI_logd("SEN4_DISABLE_COMBORESET_FOR_FW_FORCE_DOWNLOAD");
      if(msg->event == HAL_EVT_SEN4_4) {
        ret =  hal_vs_nci_send( NCI_PROP_DISABLE_COMBORESET , data , sizeof(data) );
        OSI_timer_start(nfc_hal_info.nci_timer, 1000,
                (tOSI_TIMER_CALLBACK)fw_force_update, NULL); // NFC-3143
      }
      else if(msg->event == HAL_EVT_READ) {
        nci_read_payload(msg);
        util_nci_analyzer(pkt);
        msg->event = HAL_EVT_SEN4_4;
        nfc_hal_info.sen4_info.state = SEN4_RESEND_BOOT_CMD_FW_FORCE_DOWNLOAD;
        nfc_hal_state_switch(msg, HAL_STATE_SEN4);
      }
      break;

    case SEN4_RESEND_BOOT_CMD_FW_FORCE_DOWNLOAD:
      OSI_logd("SEN4_RESEND_BOOT_CMD_FW_FORCE_DOWNLOAD");
      if(msg->event == HAL_EVT_SEN4_4) {
        device_set_mode(NFC_DEV_MODE_BOOTLOADER);
        ret = nfc_fw_send_cmd(FW_CMD_GET_BOOTINFO, sen4_boot_command, sen4_boot_command_size);
      }
      else if(msg->event == HAL_EVT_READ) { // msg->event == HAL_EVT_READ
        fw_read_payload(msg);
        msg->event = HAL_EVT_READ;
        nfc_hal_info.state = HAL_STATE_POSTINIT;
        nfc_hal_info.flag &= ~HAL_FLAG_FORCE_FW_UPDATE;
        OSI_logd("NFC need to update FW3!(force update)");
        fw_force_update();
      }
      break;

    case SEN4_T4T_RECOVERY_STEP_1:
      OSI_logd("SEN4_T4T_RECOVERY_STEP_1");
      restore_step = 0x01;
      if(msg->event != HAL_EVT_READ)
        msg->event = HAL_EVT_SEN4_4;
      hal_sen4_sm_SEN4_T4T_RECOVERY_NTF(msg, restore_step);
      break;

    case SEN4_T4T_RECOVERY_STEP_2:
      OSI_logd("SEN4_T4T_RECOVERY_STEP_2");
      restore_step = 0x02;
      if(msg->event != HAL_EVT_READ)
        msg->event = HAL_EVT_SEN4_4;
      hal_sen4_sm_SEN4_T4T_RECOVERY_NTF(msg, restore_step);
      break;

    case SEN4_T4T_RECOVERY_STEP_3:
      OSI_logd("SEN4_T4T_RECOVERY_STEP_3");
      restore_step = 0x03;
      if(msg->event != HAL_EVT_READ)
        msg->event = HAL_EVT_SEN4_4;
      hal_sen4_sm_SEN4_T4T_RECOVERY_NTF(msg, restore_step);
      break;

    case SEN4_TIMEOUT_DISABLE_COMBO:
      OSI_logd("SEN4_TIMEOUT_DISABLE_COMBO");
      if(msg->event == HAL_EVT_SEN4_4){
        ret = nfc_fw_send_cmd(FW_CMD_DISABLE_COMBO_COLDRESET, NULL, 0);
      }
      else if(msg->event == HAL_EVT_READ){
        fw_read_payload(msg);
        msg->event = HAL_EVT_SEN4_4;
        nfc_hal_info.sen4_info.state = SEN4_TIMEOUT_RESEND_BOOT_CMD;
        nfc_hal_state_switch(msg, HAL_STATE_SEN4);
      }
      break;

    case SEN4_TIMEOUT_RESEND_BOOT_CMD:
      OSI_logd("SEN4_TIMEOUT_RESEND_BOOT_CMD");
      if(msg->event == HAL_EVT_SEN4_4) {
        device_set_mode(NFC_DEV_MODE_BOOTLOADER);
        ret = nfc_fw_send_cmd(FW_CMD_GET_BOOTINFO, sen4_boot_command, sen4_boot_command_size);
      } else if(msg->event == HAL_EVT_READ) { // msg->event == HAL_EVT_READ
        fw_read_payload(msg);
        msg->event = HAL_EVT_READ;
        nfc_hal_info.state = HAL_STATE_POSTINIT;
        nfc_hal_info.flag &= ~HAL_FLAG_FORCE_FW_UPDATE;
        OSI_logd("NFC need to update FW3!(force update)");
        fw_force_update();
      }
      break;
    default:
      OSI_logd("UNKNOWN sen4_info->state = 0x%x", sen4_info->state);
      break;

  }

  OSI_logt("exit!");
}

void sen4_timeout(tNFC_HAL_MSG *msg){
  OSI_logt("enter!");
  msg->event = HAL_EVT_SEN4_4;
  nfc_hal_info.sen4_info.state = SEN4_TIMEOUT_DISABLE_COMBO;
  if(p_bl->version[3] == 0x03)
  {
    nfc_hal_info.sen4_info.state = SEN4_TIMEOUT_RESEND_BOOT_CMD;
  }
  nfc_hal_state_switch(msg, HAL_STATE_SEN4);
  OSI_logt("exit!");
}

/* TASK */
void nfc_hal_task(void) {
  tNFC_HAL_MSG *msg;
  eHAL_STATE old_st;

  OSI_logt("enter!");

  if (!nfc_hal_info.msg_task || !nfc_hal_info.nci_timer ||
      !nfc_hal_info.msg_q || !nfc_hal_info.nci_q) {
    OSI_loge("msg_task = %p, nci_timer = %p, msg_q = %p, nci_q = %p",
             nfc_hal_info.msg_task, nfc_hal_info.nci_timer, nfc_hal_info.msg_q,
             nfc_hal_info.nci_q);

    nfc_hal_deinit();
    OSI_loge("nfc_hal initialization is not succeeded.");
    nfc_stack_cback(HAL_NFC_ERROR_EVT, HAL_NFC_STATUS_FAILED);
    return;
  }

  while (OSI_task_isRun(nfc_hal_info.msg_task) == OSI_RUN) {
    msg = (tNFC_HAL_MSG *)OSI_queue_get_wait(nfc_hal_info.msg_q);
    if (!msg) continue;

    OSI_logd("Got a event: %s(%d)", event_to_string(msg->event), msg->event);
    if (msg->event == HAL_EVT_TERMINATE) {
      //[CONV] Fix VTS failure issue which occurs sometimes when nfc is off
      if(!check_sec_mode()) {
        nfc_stack_cback(HAL_NFC_CLOSE_CPLT_EVT, HAL_NFC_STATUS_OK);
        OSI_logd("exit!!");
      }
      break;
    }

    OSI_logd("current state: %s", state_to_string(nfc_hal_info.state));
    old_st = nfc_hal_info.state;
    switch (nfc_hal_info.state) {
      case HAL_STATE_INIT:
      case HAL_STATE_DEINIT:
      case HAL_STATE_OPEN:
        nfc_hal_open_sm(msg);
        break;
      case HAL_STATE_FW:
        nfc_hal_fw_sm(msg);
        break;
      case HAL_STATE_VS:
        nfc_hal_vs_sm(msg);
        break;
      case HAL_STATE_POSTINIT:
        nfc_hal_postinit_sm(msg);
        break;
      case HAL_STATE_SERVICE:
        nfc_hal_service_sm(msg);
        break;
      case HAL_STATE_GRANTED:
        nfc_hal_grant_sm(msg);
        break;
      /* START - VTS */
      case HAL_STATE_POWERCYCLE:
        nfc_hal_power_sm(msg);
        break;
      /* END - VTS */
#ifdef CONFIG_COLDRESET
      case HAL_STATE_SEN4:
        nfc_hal_sen4_sm(msg);
        break;
#endif
      default:
        break;
    }
    OSI_mem_free((tOSI_MEM_HANDLER)msg);

    if (old_st != nfc_hal_info.state) {
      OSI_logd("hal state is changed: %s -> %s", state_to_string(old_st),
               state_to_string(nfc_hal_info.state));
    }
  }
  OSI_logt("exit!");
}

/* Print */
const char *event_to_string(uint8_t event) {
  switch (event) {
    case HAL_EVT_OPEN:
      return "HAL_EVT_OPEN";
    case HAL_EVT_CORE_INIT:
      return "HAL_EVT_CORE_INIT";
    case HAL_EVT_WRITE:
      return "HAL_EVT_WRITE";
    case HAL_EVT_READ:
      return "HAL_EVT_READ";
    case HAL_EVT_CONTROL_GRANTED:
      return "HAL_EVT_CONTROL_GRANTED";
    /* START - VTS */
    case HAL_EVT_POWER_CYCLE:
      return "HAL_EVT_POWER_CYCLE";
    /* END - VTS */
    case HAL_EVT_TERMINATE:
      return "NFC_HAL_TERMINATE";
    case HAL_EVT_COMPLETE:
      return "NFC_HAL_COMPLETE";
    case HAL_EVT_COMPLETE_FAILED:
      return "NFC_HAL_COMPLETE_FAILED";
  }
  return "Uknown event.";
}

const char *state_to_string(eHAL_STATE state) {
  switch ((uint32_t)state) {
    case HAL_STATE_INIT:
      return "INIT";
    case HAL_STATE_DEINIT:
      return "DEINIT";
    case HAL_STATE_OPEN:
      return "OPEN";
    case HAL_STATE_FW:
      return "FW_UPDATE";
    case HAL_STATE_VS:
      return "VENDOR_SPECIFIC";
    case HAL_STATE_POSTINIT:
      return "POST_INIT";
    case HAL_STATE_SERVICE:
      return "SERVICE";
    case HAL_STATE_GRANTED:
      return "GRANT";
    /* START - VTS */
    case HAL_STATE_POWERCYCLE:
      return "POWER_CYCLE";
      /* END - VTS */
#ifdef CONFIG_COLDRESET
    case HAL_STATE_SEN4:
      return "SEN4_4";
#endif
  }
  return "Uknown state.";
}
