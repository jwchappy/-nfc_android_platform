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
#ifndef __NFC_SEC_HAL__
#define __NFC_SEC_HAL__

#include <hardware/nfc.h>

#include <nfcproperties.h>
#include <cutils/properties.h>

#include "hal_msg.h"
#include "osi.h"
#include "product.h"
// START [NFC2631] separate the option.
#include "hal_vs_info_common.h"
#include "hal_vs_info_single_opt.h"
#include "hal_vs_info_dual_opt.h"
//END [NFC2631] separate the option.
//#include <HalSecNfc.h>

#include "android/hardware/nfc/1.1/INfc.h"
#include "android/hardware/nfc/1.1/types.h"

#include "android/hardware/nfc/1.2/INfc.h"
#include "android/hardware/nfc/1.2/types.h"
#ifdef CONFIG_COLDRESET
#include "hal_sen4.h"
#endif

#ifndef __bool_true_false_are_defined
#define __bool_true_false_are_defined
typedef enum { false, true } bool;
#endif

/***************************************
* DEVICE
***************************************/
typedef enum {
  NFC_DEV_MODE_OFF = 0,
  NFC_DEV_MODE_ON,
  NFC_DEV_MODE_BOOTLOADER,
} eNFC_DEV_MODE;

/***************************************
* States
***************************************/
typedef enum {
  HAL_STATE_INIT,
  HAL_STATE_DEINIT,
  HAL_STATE_OPEN,
  HAL_STATE_FW,
  HAL_STATE_VS,
  HAL_STATE_POSTINIT,
  HAL_STATE_SERVICE,
  HAL_STATE_GRANTED,
  HAL_STATE_CLOSE,      /* VTS */
  HAL_STATE_POWERCYCLE, /* VTS */
#ifdef CONFIG_COLDRESET
  HAL_STATE_SEN4, /* for SEN4 */
#endif
} eHAL_STATE;

/* FW sub-state */
#define FW_DATA_PAYLOAD_MAX (256)

typedef enum {
  FW_ENTER_UPDATE_MODE = 1,
  FW_W4_FW_RSP = 0x10,
  FW_W4_ENTER_UPDATEMODE_RSP,
  FW_W4_HASH_DATA_RSP,
  FW_W4_SIGN_DATA_RSP,
  FW_W4_UPDATE_SECT_RSP,
  FW_W4_FW_DATA_RSP,
  FW_W4_COMPLETE_RSP,
  FW_W4_NCI_RSP = 0x20,
  FW_W4_NCI_PROP_FW_CFG,
  FW_W4_NCI_RESET_RSP,
  FW_W4_NCI_INIT_RSP,
} eNFC_HAL_FW_STATE;

/***************************************
* Structures
***************************************/
/* FW related */
typedef struct {
  uint8_t major;
  uint8_t build1;
  uint8_t build2;
  uint8_t target;
} tNFC_HAL_FW_VER_INFO;

typedef struct {
  unsigned char *binary;
  unsigned char *signature;
  unsigned long int signatureLen;
  unsigned char *hashCode;
  unsigned long int hashCodeLen;
  unsigned char *rawData;
  uint32_t rawDataLen;
  uint32_t cur;
#ifdef CONFIG_SECURE_BL
  unsigned char *mdc;
  uint32_t mdcCur;
  uint32_t sector_num;
#endif
} tNFC_HAL_FW_IMAGE_INFO;


#define NFC_HAL_BL_VER_KEYINFO 2
typedef struct {
  eNFC_SNFC_PRODUCTS product;
  uint8_t version[4];
  uint16_t sector_size;
  uint16_t page_size;
  uint16_t frame_max_size;
  uint16_t hw_buffer_size;
  uint16_t base_address;
} tNFC_HAL_FW_BL_INFO;

typedef struct {
  tNFC_HAL_FW_VER_INFO image_ver;
  tNFC_HAL_FW_VER_INFO fw_ver;
  tNFC_HAL_FW_IMAGE_INFO image_info;
  tNFC_HAL_FW_BL_INFO bl_info;
  eNFC_HAL_FW_STATE state;
  int target_sector;  // Target sector during FW updating
  uint8_t seq_no;     // sequence number
  uint8_t prop_feature;
} tNFC_HAL_FW_INFO;

enum {
  CFG_SLEEP_TIMEOUT = 0,
  CFG_WAKEUP_DELAY,
  CFG_RF_REG,
  CFG_RFREG_FILE,
  CFG_RFREG_FILE_FOR_THL,
  CFG_RFREG_FILE_FOR_SG,
  CFG_RFREG_FILE_FOR_MPOS,
  CFG_RO_REVISION_FOR_OLD_HW,
  CFG_RFREG_FILE_FOR_OLD_HW,
  CFG_NCI_PROP,
  CFG_FW_FILE,
  CFG_POWER_DRIVER,
  CFG_TRANS_DRIVER,
  CFG_TRACE_LEVEL,
  CFG_DATA_TRACE,
  CFG_UPDATE_MODE,
  CFG_FW_CLK_TYPE,
  CFG_FW_CLK_SPEED,
  CFG_FW_CLK_REQ,
  CFG_FW_BASE_ADDRESS,
  CFG_SECURE_BL_ENABLE
};

extern const char *cfg_name_table[];
// [START] NPT
enum { NPT_GPIO_OFF = 0, NPT_GPIO_ON, NPT_MODE_OPEN = 0x7E, NPT_MODE_CLOSE };
// [END] NPT

typedef struct {
  uint32_t sleep_timeout;
  uint32_t override_timeout;
  char fw_file[64];
#ifdef CONFIG_SECURE_BL
  uint8_t secure_bl;
#endif
} tNFC_HAL_CONFIG;

/* [CONV_NFC] Start : set REGSET */
extern const char *prop_default[];

enum {
  PROP_OMC_SALES_CODE = 0,
  PROP_CSC_SALES_CODE,
  PROP_FW_RFREG_MODE,
  PROP_REVISION
};
/* [CONV_NFC] End : set REGSET */

/* Granted related */
typedef uint8_t(tNFC_HAL_GRANT_CALLBACK)(tNFC_NCI_PKT *pkt);

extern const uint8_t HAL_GRANT_SEND_NEXT;
extern const uint8_t HAL_GRANT_WAIT_READ;
extern const uint8_t HAL_GRANT_FINISH;

/* FLAGS */
extern const uint32_t HAL_FLAG_MASK_USING_TIMER; // 0x000F
extern const uint32_t HAL_FLAG_W4_CORE_RESET_RSP;// 0x0001
extern const uint32_t HAL_FLAG_W4_CORE_INIT_RSP; //0x0002


extern const uint32_t HAL_FLAG_PROP_RESET; //0x0010;
extern const uint32_t HAL_FLAG_CLK_SET;  //0x0020;
extern const uint32_t HAL_FLAG_PROP_ONE_TIMER; //0x0040;


extern const uint32_t HAL_FLAG_MASK_ALREADY; //0x0F00
extern const uint32_t HAL_FLAG_ALREADY_RESET; //0x0100
extern const uint32_t HAL_FLAG_ALREADY_INIT; //0x0200

extern const uint32_t HAL_FLAG_MASK_SYSTEM; //0xF000
extern const uint32_t HAL_FLAG_FORCE_FW_UPDATE; //0x1000
extern const uint32_t HAL_FLAG_NTF_TRNS_ERROR; //0x2000
extern const uint32_t HAL_FLAG_RETRY_TRNS; //0x4000

/* FW UPDATE */
extern const uint8_t FW_UPDATE_STATUS_NONE; //0
extern const uint8_t FW_UPDATE_STATUS_START; //1
extern const uint8_t FW_UPDATE_STATUS_COMPLETED; //2
extern const uint8_t FW_UPDATE_STATUS_ERROR; //3

extern const uint8_t FW_UPDATE_BY_DIFFER_VER; //0x00
extern const uint8_t FW_UPDATE_BY_UPPER_VER; //0x01
extern const uint8_t FW_UPDATE_BY_FORCE_VER; //0x02

/***************************************
* Main information(context block)
***************************************/
typedef struct {
  tNFC_HAL_CONFIG cfg;
  eHAL_STATE state; /* HAL state */
  tNFC_HAL_FW_INFO fw_info;
//START [NFC2631] separate the option.
  tNFC_HAL_VS_INFO_COMMON vs_info_common;
  tNFC_HAL_VS_INFO_SINGLE_OPT vs_single_opt_info;
  tNFC_HAL_VS_INFO_DUAL_OPT vs_dual_opt_info;
//END [NFC2631] separate the option.
#ifdef CONFIG_COLDRESET
  tNFC_HAL_SEN4_INFO sen4_info;
#endif
  tOSI_TASK_HANDLER msg_task; /* HAL main task */
  tOSI_QUEUE_HANDLER msg_q;
  nfc_stack_callback_t *stack_cback;     /* Callback for HAL event */
  nfc_stack_data_callback_t *data_cback; /* Callback for data event */
  tNFC_NCI_PKT *nci_last_pkt;            /* last sent package */
  tNFC_NCI_PKT *nci_fragment_pkt;        /* Control msg flagmentation */
  tOSI_TIMER_HANDLER nci_timer;          /* Timer for NCI message */
  tOSI_TIMER_HANDLER sleep_timer;        /* Timer for NCI message */
  int trans_dev;                         /* transport device */
  int power_dev;                         /* power device */
  tOSI_QUEUE_HANDLER nci_q;
  tNFC_HAL_GRANT_CALLBACK *grant_cback;
  unsigned int flag;
  /* START [H16031401] */
  uint8_t msg_event; /* receiving message event */
  /* END [H16031401] */
} tNFC_HAL_CB;

/*************************************
 * Global
 *************************************/
extern tNFC_HAL_CB   nfc_hal_info;

/*************************************
 * NFC HAL API prototype
 *************************************/
int nfc_hal_init(void);
void nfc_hal_deinit(void);
int nfc_hal_open(nfc_stack_callback_t *p_cback, nfc_stack_data_callback_t *p_data_cback);
int nfc_hal_write(uint16_t data_len, const uint8_t *p_data);
int nfc_hal_core_initialized(uint8_t *p_core_init_rsp_params);
int nfc_hal_pre_discover();
int nfc_hal_close();
int nfc_hal_control_granted();
int nfc_hal_power_cycle();
//HIDL INfc 1.1
int nfc_hal_factory_reset(void);
int nfc_hal_closeForPowerOffCase(void);
void nfc_hal_getVendorConfig(android::hardware::nfc::V1_1::NfcConfig& config); //To-Do
//HIDL INfc 1.2
void nfc_hal_getVendorConfig_1_2(android::hardware::nfc::V1_2::NfcConfig& config); //To-Do
// [START] NPT
int nfc_hal_npt_control(uint16_t npt_type);
// [END] NPT
void nfc_hal_kernel_debug(); /* [H17081401] */
#ifdef NFC_PERSIST_LOG_ENABLE
int nfc_hal_nci_log_dump(uint8_t action);
std::string nfc_hal_get_persist_nci_log(uint8_t idx);
#endif

std::string nfc_hal_prop_get(char const* key);
void nfc_hal_prop_set(char const *key, char const *value);
void nfc_hal_set_property_info(char const *key, char const* value);
bool nfc_hal_get_property_info(char const *key, char* value, char const* initvalue);

//HIDL ISehNfc 2.0
bool nfc_hal_is_setable_property(char const *key, char const* value);
bool nfc_hal_is_npt_support();
bool nfc_hal_npt_control_enable();
bool nfc_hal_npt_control_disable();
bool nfc_hal_is_kernel_printible();
bool resetESE();

// AIDL INfc
void nfc_hal_setLogging(bool enable);     // for setEnableVerboseLogging(in boolean enable)
bool nfc_hal_isLoggingEnabled();      // for isVerboseLoggingEnabled
int nfc_hal_core_initialized_for_aidl();

/*************************************
 * NFC HAL functions.
 *************************************/
bool nfc_stack_cback(nfc_event_t event, nfc_status_t event_status);
bool nfc_data_callback(tNFC_NCI_PKT *pkt);

void nfc_hal_task(void);

/* Internal */
uint32_t FROM_LITTLE_ARRY(uint8_t* arry,int nn);
void TO_LITTLE_ARRY(uint8_t* arry,uint32_t data ,int nn);

bool IS_DUAL_OPT_CHIPS(tNFC_HAL_FW_BL_INFO* bl);
/* START - VTS */
void nfc_hal_power_sm(tNFC_HAL_MSG *msg);
/* END - VTS */
void nfc_hal_grant_sm(tNFC_HAL_MSG *msg);
void nfc_hal_service_sm(tNFC_HAL_MSG *msg);
void nfc_hal_vs_sm(tNFC_HAL_MSG *msg);
void nfc_hal_fw_sm(tNFC_HAL_MSG *msg);
void nfc_hal_postinit_sm(tNFC_HAL_MSG *msg);
void nfc_hal_open_sm(tNFC_HAL_MSG *msg);

void setSleepTimeout(int option, uint32_t timeout);

const char *event_to_string(uint8_t event);
const char *state_to_string(eHAL_STATE state);

// SM
void hal_update_sleep_timer(void);
int __send_to_device(uint8_t *data, size_t len);

// FW
void fw_force_update();
bool hal_fw_get_image_path(void);
int nfc_fw_cal_next_frame_length(tNFC_HAL_FW_INFO *fw, int max);
size_t nfc_fw_send_cmd(eNFC_FW_BLCMD cmd, uint8_t *param, size_t paramLen);
int nfc_fw_send_data(uint8_t *data, int len);
#ifdef CONFIG_SECURE_BL
size_t nfc_fw_get_secu_bl_cmd(tNFC_HAL_FW_IMAGE_INFO *img, uint8_t *data);
size_t nfc_fw_get_next_mdc(tNFC_HAL_FW_IMAGE_INFO *img, uint8_t *data);
#endif
/* [201603] Single SKU */
bool nfc_fw_get_image(tNFC_HAL_FW_INFO *fw, uint8_t keyType, bool force);
void nfc_fw_free_image(tNFC_HAL_FW_INFO *fw);
/* [201603] End */
bool nfc_fw_force_update_check(tNFC_HAL_FW_INFO *fw);
int fw_read_payload(tNFC_HAL_MSG *msg);
int check_force_fw_update_mode(void);

// NCI
int hal_nci_send(tNFC_NCI_PKT *pkt);
void hal_nci_send_reset(void);

/* START [181106] Patch for supporting NCI v2.0 */
// [3. CORE_INIT Changes]
void hal_nci_send_init(int version);
/* END [181106] Patch for supporting NCI v2.0 */

void hal_nci_send_prop_fw_cfg(uint8_t product);
void hal_nci_send_prop_get_rfreg_ver(void);
void hal_nci_send_clearLmrt(void);
void nci_init_timeout();
bool nfc_hal_prehandler(tNFC_NCI_PKT *pkt);
int nci_read_payload(tNFC_HAL_MSG *msg);
int get_clock_speed();

// VS
int hal_vs_send(uint8_t *data, size_t size);
int hal_vs_nci_send(uint8_t oid, uint8_t *data, size_t size);

// TRACE
void sec_nci_analyzer(tNFC_NCI_PKT *pkt);
/* [201603] End */

#endif  // __NFC_SEC_HAL__
