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
#include <cutils/properties.h>
#include <errno.h>
#include <string.h>

#include <iostream>
#include <map>
#include <string>

#include "device.h"
#include "hal.h"
#include "osi.h"
#include "util.h"
#ifdef NFC_PERSIST_LOG_ENABLE
#include "persistent_log.h"
#endif

#include <sys/system_properties.h>
#include "Config.h"


using namespace android::hardware::nfc::V1_1;
using namespace android::hardware::nfc::V1_2;
using android::hardware::nfc::V1_1::NfcEvent;
tNFC_HAL_CB   nfc_hal_info;

std::map<std::string, std::string> mPropertyInfo;

// [START] NPT
bool is_NPT_mode = false;
extern bool isSleep;
// [END] NPT

const int NCI_VER_1_0 = 0x10;
const int NCI_VER_2_0 = 0x20;
/*
 Name table for config file
*/
const char *cfg_name_table[] = {
    "SLEEP_TIMEOUT",
    "WAKEUP_DELAY",
    "RF_REG",
    "RFREG_FILE",
    "RFREG_FILE_FOR_THL",
    "RFREG_FILE_FOR_SG",
    "RFREG_FILE_FOR_MPOS",
    "RO_REVISION_FOR_OLD_HW",
    "RFREG_FILE_FOR_OLD_HW",
    "NCI_PROP",
    "FW_IMAGE",
    "POWER_DRIVER",
    "TRANS_DRIVER",
    "TRACE_LEVEL",
    "DATA_TRACE",
    "FW_UPDATE_MODE",
    "FW_CFG_CLK_TYPE",
    "FW_CFG_CLK_SPEED",
    "FW_CFG_CLK_REQ",
    "FW_BASE_ADDRESS",
    "SECURE_BL_ENABLE",
};

const char *prop_default[] = {"OXA", "OXA", "normal", "1"};

const uint8_t NCI_MT_CMD = 0x20;
const uint8_t NCI_MT_RSP = 0x40;
const uint8_t NCI_MT_NTF = 0x60;

const uint8_t NCI_PBF_LAST = 0x00;
const uint8_t NCI_PBF_CONTINUE = 0x10;


const uint8_t NCI_GID_CORE = 0x00;
const uint8_t NCI_GID_RF_MANAGE = 0x01;
const uint8_t NCI_GID_EE_MANAGE = 0x02;
const uint8_t NCI_GID_PROP = 0x0F;

const uint8_t NCI_PROP_FEATURE_MF_GEN_SUPPORT = 0x40;
const uint8_t NCI_PROP_FEATURE_MF_LEG_EN = 0x01;

const uint8_t NCI_CORE_RESET = 0x00;
const uint8_t NCI_CORE_INIT = 0x01;

const uint8_t NCI_PROP_AGAIN = 0x01; /* This prop oid is used only for N3 (sleep mode) */
const uint8_t NCI_PROP_GET_RFREG = 0x21;
const uint8_t NCI_PROP_SET_RFREG = 0x22;
const uint8_t NCI_PROP_GET_RFREG_VER = 0x24;
const uint8_t NCI_PROP_SET_RFREG_VER = 0x25;
const uint8_t NCI_PROP_START_RFREG = 0x26;
const uint8_t NCI_PROP_STOP_RFREG = 0x27;
const uint8_t NCI_PROP_FW_CFG = 0x28;
const uint8_t NCI_PROP_GET_OPTION_META_OID = 0x29;

#ifdef CONFIG_COLDRESET
const uint8_t NCI_PROP_T4T_RECOVER = 0x2B;
const uint8_t NCI_PROP_DISABLE_COMBORESET = 0x30;
#endif
const uint8_t NCI_PROP_SET_MF_STACK_OID = 0x2E;
const uint8_t NCI_PROP_WR_RESET = 0x2F;
const uint8_t NCI_PROP_SET_SLEEP_TIME = 0x1A; /* Last updated value: 20160530 */

const uint8_t SET_SLEEP_TIME_CFG = 0;
const uint8_t SET_SLEEP_TIME_ONCE = 1;
const uint8_t SET_SLEEP_TIME_FORCE = 2;

const uint32_t HAL_FLAG_MASK_USING_TIMER = 0x000F;
const uint32_t HAL_FLAG_W4_CORE_RESET_RSP = 0x0001;
const uint32_t HAL_FLAG_W4_CORE_INIT_RSP = 0x0002;

const uint32_t HAL_FLAG_PROP_RESET = 0x0010;
const uint32_t HAL_FLAG_CLK_SET = 0x0020;
const uint32_t HAL_FLAG_PROP_ONE_TIMER = 0x0040;

const uint32_t HAL_FLAG_MASK_ALREADY = 0x0F00;
const uint32_t HAL_FLAG_ALREADY_RESET = 0x0100;
const uint32_t HAL_FLAG_ALREADY_INIT = 0x0200;

const uint32_t HAL_FLAG_MASK_SYSTEM = 0xF000;
const uint32_t HAL_FLAG_FORCE_FW_UPDATE = 0x1000;
const uint32_t HAL_FLAG_NTF_TRNS_ERROR = 0x2000;
const uint32_t HAL_FLAG_RETRY_TRNS = 0x4000;

const uint8_t FW_UPDATE_STATUS_NONE = 0;
const uint8_t FW_UPDATE_STATUS_START = 1;
const uint8_t FW_UPDATE_STATUS_COMPLETED = 2;
const uint8_t FW_UPDATE_STATUS_ERROR = 3;

const uint8_t FW_UPDATE_BY_DIFFER_VER = 0x00;
const uint8_t FW_UPDATE_BY_UPPER_VER = 0x01;
const uint8_t FW_UPDATE_BY_FORCE_VER = 0x02;

void print_property_info();
extern bool check_sec_mode ();

/*************************************
 * Generic device handling.
 *************************************/
bool nfc_stack_cback(nfc_event_t event, nfc_status_t event_status) {
  OSI_logt("!");
  if (!nfc_hal_info.stack_cback) return false;

  nfc_hal_info.stack_cback(event, event_status);
  return true;
}

bool nfc_data_callback(tNFC_NCI_PKT *pkt) {
  uint8_t *data = (uint8_t *)pkt;
  size_t len = NCI_LEN(pkt) + NCI_HDR_SIZE;

  OSI_logt("!");
  if (!nfc_hal_info.data_cback) {
    OSI_loge(": nfc_hal_info.data_cback is null !");
    return false;
  }

  nfc_hal_info.data_cback(len, data);
  return true;
}

int nfc_hal_init(void) {
  char valueStr[PROPERTY_VALUE_MAX+1] = {0};
  bool data_trace = false;
  int trace_level = 0;
  int ret;
#ifdef CONFIG_SECURE_BL
  int secure_bl = 0;
#endif
  char csc[PROPERTY_VALUE_MAX+1] = {0};

  OSI_set_debug_level(2);
  OSI_init();

  OSI_logt("enter;");

/* [201603] Single SKU */
/* Set user prefix for configuration file */
  nfc_hal_get_property_info(NFC_PROPERTY_DYNAMIC_FW_LOADING, csc, "");

  set_user_prefix(csc);
  /* [201603] End */
  /* don't print log at user binary */
  nfc_hal_get_property_info(NFC_PROPERTY_SHIP_BINARY, valueStr, "true");
  if ( strncmp("true", valueStr, PROPERTY_VALUE_MAX) ) {
    nfc_hal_get_property_info(NFC_PROPERTY_DEBUG_LEVEL, valueStr, "");
    if ( strncmp(DEBUG_LEVEL_PROP_LOW, valueStr, PROPERTY_VALUE_MAX))
    {
      nfc_hal_get_property_info(NFC_PROPERTY_BUILD_TYPE, valueStr, "user");
      if( !strncmp("user", valueStr, PROPERTY_VALUE_MAX) ) {
        trace_level = 2;
        data_trace = true;
      } else {
        if (!get_config_int(cfg_name_table[CFG_TRACE_LEVEL], &trace_level))
          trace_level = 0;

        if (get_config_int(cfg_name_table[CFG_DATA_TRACE], &ret))
          if (ret > 0)
            data_trace = true;
      }
    }
  }

  bool ret_Config = get_config_int(cfg_name_table[CFG_TRACE_LEVEL], &trace_level);
  if(ret_Config == false)
    OSI_loge("cannot find trace_level property");
  OSI_loge("set log level : %d", trace_level);
  OSI_set_debug_level(trace_level);

  memset(&nfc_hal_info, 0, sizeof(nfc_hal_info));
  // contenxt init
  nfc_hal_info.state = HAL_STATE_INIT;
  nfc_hal_info.stack_cback = NULL;
  nfc_hal_info.data_cback = NULL;
  nfc_hal_info.nci_last_pkt = (tNFC_NCI_PKT *)OSI_mem_get(NCI_CTRL_SIZE);
  nfc_hal_info.nci_fragment_pkt = NULL;
  nfc_hal_info.msg_task = OSI_task_allocate("hal_task", nfc_hal_task);
  nfc_hal_info.nci_timer = OSI_timer_allocate("nci_timer");
  nfc_hal_info.sleep_timer = OSI_timer_allocate("sleep_timer");
  nfc_hal_info.msg_q = OSI_queue_allocate("msg_q");
  nfc_hal_info.nci_q = OSI_queue_allocate("nci_q");

  /* [201603] Single SKU */
  // Remove code
  /* [201603] End */
  setSleepTimeout(SET_SLEEP_TIME_CFG, 5000);
  if (!nfc_hal_info.msg_task || !nfc_hal_info.nci_timer ||
      !nfc_hal_info.sleep_timer || !nfc_hal_info.msg_q || !nfc_hal_info.nci_q) {
    nfc_hal_deinit();
    return -EPERM;
  }

#ifdef CONFIG_SECURE_BL
  ret_Config = get_config_int(cfg_name_table[CFG_SECURE_BL_ENABLE], &secure_bl);
  if(ret_Config == false) {
    OSI_loge("cannot find secure bootloader enable property");
  } else {
    OSI_logt("set secure bootloader enable : %d", secure_bl);
  }
  nfc_hal_info.cfg.secure_bl = secure_bl;
#endif

  data_trace = true;      // jwc_dbg_0203_001
  if (device_init(data_trace)) {
    nfc_hal_deinit();
    return -EPERM;
  }

  // [START] NPT /* START_SLSI [S17092001] */
//  is_NPT_mode = false;
//  device_npt_control(0);
  // [END] NPT

  OSI_logt("succeed;");
  return 0;
}

void nfc_hal_deinit(void) {
  OSI_logt("enter;");

  // [START] NPT
  is_NPT_mode = false;
  device_npt_control(0);
  // [END] NPT

  device_close();

  nfc_hal_info.state = HAL_STATE_DEINIT;
  OSI_task_kill(nfc_hal_info.msg_task);
  nfc_hal_info.stack_cback = NULL;
  nfc_hal_info.data_cback = NULL;
  OSI_mem_free((tOSI_MEM_HANDLER)nfc_hal_info.nci_last_pkt);
  nfc_hal_info.nci_last_pkt = NULL;
  OSI_mem_free((tOSI_MEM_HANDLER)nfc_hal_info.nci_fragment_pkt);
  nfc_hal_info.nci_fragment_pkt = NULL;
  OSI_timer_free(nfc_hal_info.nci_timer);
  OSI_timer_free(nfc_hal_info.sleep_timer);
  OSI_queue_free(nfc_hal_info.msg_q);
  OSI_queue_free(nfc_hal_info.nci_q);

  OSI_deinit();
  OSI_logt("exit;");
}

// [START] NPT
int nfc_hal_NPT_open(nfc_stack_callback_t *p_cback,
                     nfc_stack_data_callback_t *p_data_cback) {
  OSI_logt("enter;");
  if (npt_device_open()) return -EPERM;

  if (OSI_OK != OSI_task_run(nfc_hal_info.msg_task)) {
    nfc_hal_deinit();
    return -EPERM;
  }

  nfc_hal_info.stack_cback = p_cback;
  nfc_hal_info.data_cback = p_data_cback;

  nfc_hal_info.state = HAL_STATE_SERVICE;
#if 0
    msg = (tNFC_HAL_MSG*)OSI_mem_get(HAL_EVT_SIZE);
    if (msg != NULL)
    {
        msg->event = HAL_EVT_COMPLETE;
        OSI_queue_put(nfc_hal_info.msg_q, (void *)msg);
    }
#endif

  /* [nfcwithlsi-89] patch cover auth in NFC OFF mode for SEN6/SN6/RN6 */
  uint8_t iclockspeed = 0x10;
  iclockspeed = (uint8_t)get_clock_speed();
  OSI_logt("send RF clock cmd (0x%x)for NPT on NFC OFF", iclockspeed);
  hal_vs_nci_send(NCI_PROP_FW_CFG, &iclockspeed, 1);
  OSI_delay(30);

  OSI_logt("exit;");
  return 0;
}
// [END] NPT

int nfc_hal_open(nfc_stack_callback_t *p_cback,
                 nfc_stack_data_callback_t *p_data_cback) {
  tNFC_HAL_MSG *msg;

  OSI_logt("enter;");
  /* START - VTS */
  if (nfc_hal_info.state == HAL_STATE_POSTINIT) {
    OSI_logt("SAMSUNG Hal already open");
    msg = (tNFC_HAL_MSG*)OSI_mem_get(HAL_EVT_SIZE);
    if (msg != NULL) {
      nfc_hal_info.stack_cback = p_cback;
      nfc_hal_info.data_cback = p_data_cback;
      nfc_hal_info.state = HAL_STATE_OPEN;
      msg->event = HAL_EVT_OPEN;
      OSI_queue_put(nfc_hal_info.msg_q, (void*)msg);
    }
    return 0;
  }
  /* END - VTS */

  /* Initialize HAL */
  nfc_hal_init();

  // [START] NPT
  if (true == is_NPT_mode) return nfc_hal_NPT_open(p_cback, p_data_cback);
  // [END] NPT

  if (device_open()) {
    OSI_loge("Custom kernel detected. Reject HAL open and NFC initialization.");
    return -EPERM;
  }

  if (OSI_OK != OSI_task_run(nfc_hal_info.msg_task)) {
    nfc_hal_deinit();
    return -EPERM;
  }

  nfc_hal_info.stack_cback = p_cback;
  nfc_hal_info.data_cback = p_data_cback;
  nfc_hal_info.state = HAL_STATE_OPEN;

  msg = (tNFC_HAL_MSG *)OSI_mem_get(HAL_EVT_SIZE);
  if (msg != NULL) {
    msg->event = HAL_EVT_OPEN;
    OSI_queue_put(nfc_hal_info.msg_q, (void *)msg);
  }
  OSI_logt("exit;");
  return 0;
}

int nfc_hal_close(){
  tNFC_HAL_MSG *msg;

  OSI_logt("enter;");
  /* START - VTS */
  if (nfc_hal_info.state == HAL_STATE_CLOSE) {
    OSI_logt("SAMSUNG HAL already closed");
    return 1; //FAILED
  }
  /* END - VTS */

  msg = (tNFC_HAL_MSG *)OSI_mem_get(HAL_EVT_SIZE);
  if (msg != NULL) {
    msg->event = HAL_EVT_TERMINATE;
    OSI_queue_put(nfc_hal_info.msg_q, (void *)msg);
  }

  //[CONV] Fix VTS failure issue which occurs sometimes when nfc is off
  if(check_sec_mode()) {
    OSI_logt("enter;");
    OSI_task_stop(nfc_hal_info.msg_task);
    OSI_logt("enter;");
  } else {
    usleep(20 * 1000);
  }

  device_sleep();
  device_close();

  nfc_hal_info.state = HAL_STATE_CLOSE; /* VTS */

  //[CONV] Fix VTS failure issue which occurs sometimes when nfc is off
  if(check_sec_mode()) {
    OSI_logd("nfc_hal_close : Send HAL_NFC_CLOSE_CPLT_EVT(ok)");
    nfc_stack_cback(HAL_NFC_CLOSE_CPLT_EVT, HAL_NFC_STATUS_OK);
  }

  // [START] NPT /* START_SLSI [S17092001] */
  if (true == is_NPT_mode) nfc_hal_deinit();
  // [END] NPT

  /* START - For higher than Android-8.0 */
  OSI_deinit();
  /* END - For higher than Android-8.0 */

  OSI_logt("exit;");
  return 0;
}
int nfc_hal_write(uint16_t data_len,
                  const uint8_t *p_data) {
  tNFC_HAL_MSG *msg;
  size_t size = (size_t)data_len;

  OSI_logt("enter;");

  msg = (tNFC_HAL_MSG *)OSI_mem_get(size + HAL_EVT_SIZE);
  if (msg != NULL) {
    msg->event = HAL_EVT_WRITE;
    memcpy((uint8_t *)&msg->nci_packet, p_data, size);
    OSI_queue_put(nfc_hal_info.msg_q, (void *)msg);
  }

  OSI_logt("exit;");
  return size; /* VTS */
}

int nfc_hal_core_initialized(uint8_t *p_core_init_rsp_params)
{
  tNFC_HAL_MSG *msg;
  size_t size = (size_t)p_core_init_rsp_params[2] + 3;

  OSI_logt("enter;");

  msg = (tNFC_HAL_MSG *)OSI_mem_get(size + HAL_EVT_SIZE);
  if (msg != NULL) {
    msg->event = HAL_EVT_CORE_INIT;
    memcpy((uint8_t *)&msg->nci_packet, p_core_init_rsp_params, size);

    OSI_queue_put(nfc_hal_info.msg_q, (void *)msg);
  }
  OSI_logt("exit;");
  return 0;
}

int nfc_hal_pre_discover(){
  OSI_logt("enter;");

/*
  msg = (tNFC_HAL_MSG *)OSI_mem_get(HAL_EVT_SIZE);
  if (msg != NULL) {
    msg->event = HAL_EVT_PRE_DISCOVER;
    OSI_queue_put(nfc_hal_info.msg_q, (void *)msg);
  }
*/
  OSI_logt("exit;");
  return 0;
}

int nfc_hal_control_granted() {
  tNFC_HAL_MSG *msg;

  OSI_logt("enter;");

  msg = (tNFC_HAL_MSG *)OSI_mem_get(HAL_EVT_SIZE);
  if (msg != NULL) {
    msg->event = HAL_EVT_CONTROL_GRANTED;
    OSI_queue_put(nfc_hal_info.msg_q, (void *)msg);
  }
  OSI_logt("exit;");
  return 0;
}

int nfc_hal_power_cycle() {
  OSI_logt("enter;");

  /* START - VTS */
  tNFC_HAL_MSG *msg;
  if (nfc_hal_info.state == HAL_STATE_CLOSE) {
    OSI_logt("SAMSUNG Hal already closed, ignoring power cycle");
    return NFC_STATUS_FAILED;
  }

  msg = (tNFC_HAL_MSG *)OSI_mem_get(HAL_EVT_SIZE);
  if (msg != NULL) {
    msg->event = HAL_EVT_POWER_CYCLE;
    OSI_queue_put(nfc_hal_info.msg_q, (void *)msg);
  }
  /* END - VTS */

  OSI_logt("exit;");
  return 0;
}

#ifdef NFC_PERSIST_LOG_ENABLE
int nfc_hal_nci_log_dump(uint8_t action) {
  int idx = 0;
  OSI_logt("enter;");
  idx = store_log(action);
  OSI_logt("exit;");
  return idx;
}

std::string nfc_hal_get_persist_nci_log(uint8_t idx) {
  char buf[MAX_BUFFER_SIZE + CMD_BUFFER_SIZE + LAST_LINE_SIZE + 1] = {0};

  getPersistNciLog(buf, idx);
  OSI_logt("exit;");

  std::string result(buf);

  return result;
}
#endif

// [START] NPT
int nfc_hal_npt_control(__attribute__((unused)) uint16_t npt_type) {
  OSI_logt("enter;");
  if (NPT_MODE_OPEN == npt_type) {
    is_NPT_mode = true;
    isSleep = false;
  } else if (NPT_MODE_CLOSE == npt_type) {
    is_NPT_mode = false;
  }
  OSI_logt("exit;");
  return 0;
}
// [END] NPT

/* [START] kernel debug */
void nfc_hal_kernel_debug() { /* [H17081401] */
  OSI_logt("enter;");
  int ret = sec_kernel_debug();
  OSI_logt("exit; %d", ret);
}
/* [END] kernel debug */

void setSleepTimeout(int option, uint32_t timeout) {
  nfc_hal_info.flag &= ~HAL_FLAG_PROP_ONE_TIMER;
  nfc_hal_info.cfg.override_timeout = 0;

  if (option == SET_SLEEP_TIME_CFG) {
    if (!get_config_int(cfg_name_table[CFG_SLEEP_TIMEOUT],
                        (int *)&nfc_hal_info.cfg.sleep_timeout))
      nfc_hal_info.cfg.sleep_timeout = timeout;
  } else if (option == SET_SLEEP_TIME_ONCE) {
    nfc_hal_info.cfg.override_timeout = timeout;
    nfc_hal_info.flag |= HAL_FLAG_PROP_ONE_TIMER;
  } else if (option == SET_SLEEP_TIME_FORCE)
    nfc_hal_info.cfg.sleep_timeout = timeout;
  else
    ALOGE("Unknown option: %d", option);

  if (nfc_hal_info.flag & HAL_FLAG_PROP_ONE_TIMER)
    OSI_logd("Override timeout is %d ms", nfc_hal_info.cfg.override_timeout);
  OSI_logd("Sleep timeout is %d ms", nfc_hal_info.cfg.sleep_timeout);
}

int nfc_hal_factory_reset(void){
  OSI_logt("enter;");
  //TO DO impl
  OSI_logt("exit;");

  return 0;
}

int nfc_hal_closeForPowerOffCase(void){
  OSI_logt("enter;");
  nfc_hal_close();
  OSI_logt("exit;");

  return 0;
}


void nfc_hal_getVendorConfig(android::hardware::nfc::V1_1::NfcConfig& config) {
  OSI_logt("enter;");
  const int MAX_CONFIG_STRING_LEN = 260 ;//
  unsigned long num = 0;
  std::array<uint8_t, MAX_CONFIG_STRING_LEN> buffer;
  buffer.fill(0);
  long retlen = 0;
  memset(&config, 0x00, sizeof(android::hardware::nfc::V1_1::NfcConfig));
  config.nfaPollBailOutMode = false; // No bailOut set
  if (GetNumValue(NAME_ISO_DEP_MAX_TRANSCEIVE, &num, sizeof(num))) {
    config.maxIsoDepTransceiveLength = (uint32_t)num;
  }
  if (GetNumValue(NAME_DEFAULT_OFFHOST_ROUTE, &num, sizeof(num))) {
    config.defaultOffHostRoute = (uint8_t)num;
  }
  if (GetNumValue(NAME_DEFAULT_NFCF_ROUTE, &num, sizeof(num))) {
    config.defaultOffHostRouteFelica = (uint8_t)num;
  }
  if (GetNumValue(NAME_DEFAULT_SYS_CODE_ROUTE, &num, sizeof(num))) {
    config.defaultSystemCodeRoute = (uint8_t)num;
  }
  if (GetNumValue(NAME_DEFAULT_SYS_CODE_PWR_STATE, &num, sizeof(num))) {
    config.defaultSystemCodePowerState = (uint8_t)num;
  }
  if (GetNumValue(NAME_DEFAULT_ROUTE, &num, sizeof(num))) {
    config.defaultRoute = (uint8_t)num;
    OSI_logt("mDefaultRoute is %d ",(uint8_t)num);
  }
  if (GetByteArrayValue(NAME_DEVICE_HOST_WHITE_LIST, (char*)buffer.data(), buffer.size(), &retlen)) {
    config.hostWhitelist.resize(retlen);
    size_t i;
    for(i = 0; i < (size_t)retlen; i++)
      config.hostWhitelist[i] = buffer[i];
  }
  if (GetNumValue(NAME_OFF_HOST_ESE_PIPE_ID, &num, sizeof(num))) {
    config.offHostESEPipeId = (uint8_t)num;
  }
  if (GetNumValue(NAME_OFF_HOST_SIM_PIPE_ID, &num, sizeof(num))) {
    config.offHostSIMPipeId = (uint8_t)num;
  }
  if ((GetByteArrayValue(NAME_NFA_PROPRIETARY_CFG, (char*)buffer.data(), buffer.size(), &retlen))
         && (retlen == 9)) {



    config.nfaProprietaryCfg.protocol18092Active = (uint8_t) buffer[0];
    config.nfaProprietaryCfg.protocolBPrime = (uint8_t) buffer[1];
    config.nfaProprietaryCfg.protocolDual = (uint8_t) buffer[2];
    config.nfaProprietaryCfg.protocol15693 = (uint8_t) buffer[3];
    config.nfaProprietaryCfg.protocolKovio = (uint8_t) buffer[4];
    config.nfaProprietaryCfg.protocolMifare = (uint8_t) buffer[5];
    config.nfaProprietaryCfg.discoveryPollKovio = (uint8_t) buffer[6];
    config.nfaProprietaryCfg.discoveryPollBPrime = (uint8_t) buffer[7];
    config.nfaProprietaryCfg.discoveryListenBPrime = (uint8_t) buffer[8];
  } else {
 /*
   Set to 0xFF if unsupported
   byte[0] NCI_PROTOCOL_18092_ACTIVE
   byte[1] NCI_PROTOCOL_B_PRIME
   byte[2] NCI_PROTOCOL_DUAL
   byte[3] NCI_PROTOCOL_15693
   byte[4] NCI_PROTOCOL_KOVIO
   byte[5] NCI_PROTOCOL_MIFARE
   byte[6] NCI_DISCOVERY_TYPE_POLL_KOVIO
   byte[7] NCI_DISCOVERY_TYPE_POLL_B_PRIME
   byte[8] NCI_DISCOVERY_TYPE_LISTEN_B_PRIME
   NFA_PROPRIETARY_CFG={00, 81, 82, 80, 8A, 81, 70, 74, F4}

   LSI ProprietaryCfg {00, 81, 82, 80, 8A, 81, 70, 74, F4} hardcorded in HAL
 */
     config.nfaProprietaryCfg.protocol18092Active = (uint8_t) 0x00;
     config.nfaProprietaryCfg.protocolBPrime = (uint8_t) 0x81;
     config.nfaProprietaryCfg.protocolDual = (uint8_t) 0x82;
     config.nfaProprietaryCfg.protocol15693 = (uint8_t) 0x80;
     config.nfaProprietaryCfg.protocolKovio = (uint8_t) 0x8A;
     config.nfaProprietaryCfg.protocolMifare = (uint8_t) 0x81;
     config.nfaProprietaryCfg.discoveryPollKovio = (uint8_t) 0x70;
     config.nfaProprietaryCfg.discoveryPollBPrime = (uint8_t) 0x74;
     config.nfaProprietaryCfg.discoveryListenBPrime = (uint8_t) 0xF4;
  }
  if ((GetNumValue(NAME_PRESENCE_CHECK_ALGORITHM, &num, sizeof(num))) && (num <= 5) ) {
      config.presenceCheckAlgorithm = (PresenceCheckAlgorithm)num;
  }
  OSI_logt("exit;");
}

void nfc_hal_getVendorConfig_1_2(android::hardware::nfc::V1_2::NfcConfig& config){

  OSI_logt("enter;");
  unsigned long num = 0;
  const int MAX_CONFIG_STRING_LEN = 260 ;//
  std::array<uint8_t, MAX_CONFIG_STRING_LEN> buffer;
  buffer.fill(0);
  long retlen = 0;
  memset(&config, 0x00, sizeof(android::hardware::nfc::V1_2::NfcConfig));
  nfc_hal_getVendorConfig(config.v1_1);

  if (GetByteArrayValue(NAME_OFFHOST_ROUTE_UICC, (char*)buffer.data(), buffer.size(), &retlen)) {
    config.offHostRouteUicc.resize(retlen);
    size_t i;
    for(i = 0; i < (size_t)retlen; i++)
      config.offHostRouteUicc[i] = buffer[i];
  }
  if (GetByteArrayValue(NAME_OFFHOST_ROUTE_ESE, (char*)buffer.data(), buffer.size(), &retlen)) {
    config.offHostRouteEse.resize(retlen);
    size_t i;
    for(i = 0; i < (size_t)retlen; i++)
      config.offHostRouteEse[i] = buffer[i];
  }
  if (GetNumValue(NAME_DEFAULT_ISODEP_ROUTE, &num, sizeof(num))) {
    config.defaultIsoDepRoute = (uint8_t)num;
  }
  OSI_logt("exit;");

}
std::string nfc_hal_prop_get(char const* key){

//VENDOR_HIDL
  char vendor[256] = "vendor.";
  strncat(vendor, key, sizeof(vendor) - 8);      // NFCWITHLSI-64
  char buffer[256];

  property_get (vendor, buffer, "");

  std::string result(buffer);
  return result;
}
void nfc_hal_prop_set(char const *key, char const* value){

  char vendor[256] = "vendor.";
  strncat(vendor, key, sizeof(vendor) - 8);      // NFCWITHLSI-64

  property_set (vendor, value);
  OSI_logt("%s", vendor);
}

void nfc_hal_set_property_info(char const *key, char const* value) {
  OSI_logt("key : %s value : %s", key, value);
  property_set(key, value);
}

/* return true if key/value exist */
bool nfc_hal_get_property_info(char const *key, char* value, char const* initvalue) {
  memset(value, 0, PROPERTY_VALUE_MAX);

  property_get(key, value, initvalue);
  if( strlen( value ) > 0 ) {
    OSI_logt("key [%s] %s", key, value);
    return true;
  }
  else {
    OSI_logt("key [%s] is not found!", key);
    return false;
  }

  return true;
}

//HIDL ISehNfc
bool nfc_hal_is_setable_property(__attribute__((unused)) char const *key, __attribute__((unused)) char const* value){
  return true;// always true (overwrite support)
}

bool nfc_hal_is_npt_support(){
  return true;// LSI support
}

bool nfc_hal_npt_control_enable(){
  int ret = nfc_hal_npt_control(NPT_MODE_OPEN);

  if(ret == 0)
    return true;
  else
    return false;
}

bool nfc_hal_npt_control_disable(){
  int ret = nfc_hal_npt_control(NPT_MODE_CLOSE);
  if(ret == 0)
    return true;
  else
    return false;
}
bool nfc_hal_is_kernel_printible(){

  return check_valid_pw_driver();

}

uint32_t FROM_LITTLE_ARRY(uint8_t* arry, int nn){
    int n = nn;
    uint32_t ret = 0;

    while (n--) ret += ((*((arry) + n)) << (n * 8));

    return ret;
}
void TO_LITTLE_ARRY(uint8_t* arry, uint32_t data, int nn){
    int n = nn;
    while (n--) *((arry) + n) = (uint8_t)(((data) >> (n * 8))) & 0xFF;
}
bool resetESE(){
#ifdef CONFIG_COLDRESET
  tNFC_HAL_FW_INFO *fw = &nfc_hal_info.fw_info;
  tNFC_HAL_FW_BL_INFO *bl = &fw->bl_info;
  int isColdreset_support = 0;

  bool ret_Config = get_config_int("COLDRESET_SUPPORT", &isColdreset_support);
  if(ret_Config == false)
    OSI_loge("cannot find COLDRESET_SUPPORT property");

  if(isColdreset_support == 0 || bl->version[0] < SNFC_N84)
  {
    OSI_loge("Coldreset Not support!!!");
    return false;
  }
  OSI_logt("input arguement not used, caller id set to 0");
  device_coldreset(0x00);//nfc hal caller_id is 0
  return true;
#else
  return false;//LSI not support
#endif
}

// AIDL INfc
// for setEnableVerboseLogging(in boolean enable)
void nfc_hal_setLogging(bool enable) {
  if(!enable)
    OSI_set_debug_level(0);
  else
    OSI_set_debug_level(2);
}

// for isVerboseLoggingEnabled
bool nfc_hal_isLoggingEnabled() {
  if(osi_debug_level == 0x00)
    return false;

  return true;
}

int nfc_hal_core_initialized_for_aidl() {
  OSI_logt("enter;");
  tNFC_HAL_MSG *msg;
  msg = (tNFC_HAL_MSG *)OSI_mem_get(HAL_EVT_SIZE);
  if (msg != NULL) {
    OSI_logt("send  HAL_EVT_CORE_INIT");
    msg->event = HAL_EVT_CORE_INIT;
    OSI_queue_put(nfc_hal_info.msg_q, (void *)msg);
    return 0;
  }
  else
    OSI_logt("nfc_hal_core_initialized_for_aidl : msg is null;");

  OSI_logt("exit;");

  return 0;  // return != 0 to signal ready immediate
}
