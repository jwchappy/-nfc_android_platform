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

#ifndef __NFC_SEC_HALMSG__
#define __NFC_SEC_HALMSG__

/***************************************
* NCI
***************************************/
#define HAL_EVT_SIZE 1
#define NCI_HDR_SIZE 3
#define NCI_MAX_PAYLOAD 0xFF
#define NCI_CTRL_SIZE (NCI_HDR_SIZE + NCI_MAX_PAYLOAD)

typedef struct {
  uint8_t oct0;
  uint8_t oid;
  uint8_t len;
  uint8_t payload[NCI_MAX_PAYLOAD];
} tNFC_NCI_PKT;

/* START [181106] Patch for supporting NCI v2.0 */
// [1. NCI Version Management]
extern const int NCI_VER_1_0;
extern const int NCI_VER_2_0;
/* END [181106] Patch for supporting NCI v2.0 */

extern const uint8_t NCI_MF_INFO_SIZE;
extern const uint8_t NCI_INIT_PROP_FEATURE_BYTE;

uint8_t NCI_MT(tNFC_NCI_PKT *x);
uint8_t NCI_PBF(tNFC_NCI_PKT *x);
uint8_t NCI_GID(tNFC_NCI_PKT *x);
uint8_t NCI_OID(tNFC_NCI_PKT *x);
uint8_t NCI_LEN(tNFC_NCI_PKT *x);
uint8_t* NCI_PAYLOAD(tNFC_NCI_PKT *x);
uint8_t NCI_STATUS(tNFC_NCI_PKT *x);
uint8_t* NCI_MF_INFO(tNFC_NCI_PKT *x);
uint8_t NCI_PKT_LEN(tNFC_NCI_PKT *x);
uint8_t NCI_PROP_FEATURE_BYTE(tNFC_NCI_PKT *x);


extern const uint8_t NCI_MT_CMD;
extern const uint8_t NCI_MT_RSP;
extern const uint8_t NCI_MT_NTF;

extern const uint8_t NCI_PBF_LAST;
extern const uint8_t NCI_PBF_CONTINUE;

extern const uint8_t NCI_GID_CORE;
extern const uint8_t NCI_GID_RF_MANAGE;
extern const uint8_t NCI_GID_EE_MANAGE;
extern const uint8_t NCI_GID_PROP;

extern const uint8_t NCI_PROP_FEATURE_MF_GEN_SUPPORT;
extern const uint8_t NCI_PROP_FEATURE_MF_LEG_EN;

extern const uint8_t NCI_CORE_RESET;
extern const uint8_t NCI_CORE_INIT;

extern const uint8_t NCI_PROP_AGAIN;/* This prop oid is used only for N3 (sleep mode) */
extern const uint8_t NCI_PROP_GET_RFREG;
extern const uint8_t NCI_PROP_SET_RFREG;
extern const uint8_t NCI_PROP_GET_RFREG_VER;
extern const uint8_t NCI_PROP_SET_RFREG_VER;
extern const uint8_t NCI_PROP_START_RFREG;
extern const uint8_t NCI_PROP_STOP_RFREG;
extern const uint8_t NCI_PROP_FW_CFG;
extern const uint8_t NCI_PROP_GET_OPTION_META_OID;

#ifdef CONFIG_COLDRESET
extern const uint8_t NCI_PROP_T4T_RECOVER;
extern const uint8_t NCI_PROP_DISABLE_COMBORESET;
#endif
extern const uint8_t  NCI_PROP_SET_MF_STACK_OID;
extern const uint8_t  NCI_PROP_WR_RESET;
extern const uint8_t  NCI_PROP_SET_SLEEP_TIME; /* Last updated value: 20160530 */

extern const uint8_t  SET_SLEEP_TIME_CFG;
extern const uint8_t  SET_SLEEP_TIME_ONCE;
extern const uint8_t  SET_SLEEP_TIME_FORCE;

/* Response Value for Clock Setting. */
#define NCI_CLOCK_STATUS_SYNTAX_ERROR 0x01
#define NCI_CLOCK_STATUS_MISMATCHED 0x02
#define NCI_CLOCK_STATUS_FULL 0x03
/***************************************
* BOOTLOADER
***************************************/
#define NCI_STATUS_OK 0x00
#define NCI_STATUS_E_SYNTAX 0x05

#define FW_HDR_SIZE 4
typedef struct {
  uint8_t type;
  uint8_t code;
  uint16_t len;
  uint8_t payload[NCI_MAX_PAYLOAD + 1];
} tNFC_FW_PKT;
#define FW_PAYLOAD(x) ((x)->payload)

/* type */
typedef enum { FW_MSG_CMD = 0, FW_MSG_RSP, FW_MSG_DATA } eNFC_FW_BLTYPE;

/* commands */
typedef enum {
  FW_CMD_RESET = 0,
  FW_CMD_GET_BOOTINFO,
  FW_CMD_ENTER_UPDATEMODE,
  FW_CMD_UPDATE_PAGE,
  FW_CMD_UPDATE_SECT,
  FW_CMD_COMPLETE_UPDATE_MODE,
#ifdef CONFIG_COLDRESET
  FW_CMD_DISABLE_COMBO_COLDRESET=8,
#endif
} eNFC_FW_BLCMD;

/* return value */
enum {
  FW_RET_SUCCESS = 0,
  FW_RET_MESSAGE_TYPE_INVALID,
  FW_RET_COMMAND_INVALID,
  FW_RET_PAGE_DATA_OVERFLOW,
  FW_RET_SECT_DATA_OVERFLOW,
  FW_RET_AUTHENTICATION_FAIL,
  FW_RET_FLASH_OPERATION_FAIL,
  FW_RET_ADDRESS_OUT_OF_RANGE,
  FW_RET_PARAMETER_INVALID
};

/* error value */
enum {
  FW_ERR_NOERROR = 0,
  FW_ERR_FRAME_CHECKSUM_FAIL,
  FW_ERR_FRAME_INVALID_LENGTH,
  FW_ERR_FRAME_HIF_ERROR,
  FW_ERR_MESSAGE_INVALID,
  FW_ERR_COMMAND_INVALID,
  FW_ERR_PAGE_DATA_OVERFLOW,
  FW_ERR_SECT_DATA_OVERFLOW,
  FW_ERR_AUTHENTICATION_FAIL,
  FW_ERR_IMAGE_VERIFICATION_FAIL,
  FW_ERR_FLASH_OPERATION_FAIL,
  FW_ERR_ADDRESS_OUT_OF_RANGE,
  FW_ERR_PARAMETER_INVALID,
  FW_ERR_INTERRUPTED_BY_RESET
};

/***************************************
* HAL Message
***************************************/
#define MSG_EVENT_SIZE 1
typedef struct {
  uint8_t event;
  union {
    tNFC_NCI_PKT nci_packet;
    tNFC_FW_PKT fw_packet;
    uint8_t param[NCI_CTRL_SIZE];
  };
} tNFC_HAL_MSG;

#define HAL_EVT_OPEN 0x00
#define HAL_EVT_CORE_INIT 0x01
#define HAL_EVT_PRE_DISCOVER 0x02
#define HAL_EVT_WRITE 0x03
#define HAL_EVT_READ 0x04
#define HAL_EVT_CONTROL_GRANTED 0x05
#define HAL_EVT_TERMINATE 0x06
/* START - VTS */
#define HAL_EVT_POWER_CYCLE 0x07
/* END - VTS */
#ifdef CONFIG_COLDRESET
#define HAL_EVT_SEN4_4 0x0E
#endif
#define HAL_EVT_COMPLETE 0xF0
#define HAL_EVT_COMPLETE_FAILED 0xF1

/***************************************
* NFC Message
***************************************/
#define NFC_STATUS_OK 0x00
#define NFC_STATUS_FAILED 0x01

#endif  //__NFC_SEC_HALMSG__
