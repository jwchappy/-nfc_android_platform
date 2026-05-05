/*
 *    Copyright (C) 2020 SAMSUNG S.LSI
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
 *   Author: Sanghyeon Han <sss.han@samsung.com>
 *   Version: 2.0
 *
 */

#include <hardware/nfc.h>
#include "hal_msg.h"
#include "osi.h"
#include "util.h"
#include "product.h"
#include "hal.h"

#ifdef CONFIG_COLDRESET

#ifndef __NFC_SEC_HAL_SEN4__
#define __NFC_SEC_HAL_SEN4__
#define DEF_CP_TRIGGER_TYPE 1
#define DEF_CP_DEFAULT_TYPE 0
#define DEF_COLDRESET_SUPPORT 0

extern int wakeup_delay;
extern int ese_delay;
extern int cp_triger_type;
extern int cp_default_type;
extern int isColdreset_support;
extern int isEseCrashed;
extern uint8_t sen4_boot_command[10];
extern uint8_t sen4_boot_command_size;

extern bool T4T_PROP_SEND_FLAG;    //T4T_PROP_SEND_FLAG is true? store t4t backup data
extern int  T4T_PROP_SEND_STEP;
extern bool T4T_PROP_RECOVER_FLAG;//Recover flag is true? don't send data
extern uint8_t T4T_PROP_DATA1[0xC8+2];
extern uint8_t T4T_PROP_DATA2[0xC8+2];
extern uint8_t T4T_PROP_DATA3[0x70+2];
extern uint8_t * p_t4t_prop_data_arr[4];
extern uint8_t T4T_PROP_DATA_SIZE[4];
extern uint8_t T4T_PROP_DATA_LENGTH[4];
extern tNFC_HAL_MSG *sen4_msg;


size_t set_config_for_sen4();

bool isSEN4_4_Bootloader();
bool checkT4TrecoverySkip();

void sen4_timeout(tNFC_HAL_MSG *msg);

extern int t4t_recovery_error_type;
extern const char *t4t_recovery_error_log[5];

int retry_store_t4t_data_length();
int retry_store_t4t_data(int RECOVER_STEP);
int store_t4t_data_length();
void load_t4t_file_length();
void clear_t4t_length_data_file();
int store_t4t_data(int RECOVER_STEP);
void load_t4t_file(int STEP);




enum {
T4T_RECOVERY_NONE = 0,
T4T_RECOVERY_SENDED = 1,
T4T_RECOVERY_RECEIVED = 2,
T4T_RECOVERY_ERROR_TYPE_BIGDATA = 3,
T4T_RECOVERY_ERROR_TYPE_NOT_SUPPORT_VERSION = 4,
}T4T_RECOVERY_ERROR_TYPE;

/***************************************
* States
***************************************/

/* VS sub-state */
typedef enum {
  SEN4_OPEN,
  SEN4_FIRMWARE_DOWNLOAD,
  SEN4_T4T_RECOVERY,
  SEN4_DISABLE_COMBORESET_FOR_FIRMWARE_DOWNLOAD,
  SEN4_RESEND_BOOT_CMD_FIRMWARD_DOWNLOAD,

  SEN4_FORCE_FIRMWARE_DOWNLOAD,
  SEN4_DISABLE_COMBORESET_FOR_FW_FORCE_DOWNLOAD,
  SEN4_RESEND_BOOT_CMD_FW_FORCE_DOWNLOAD,
  SEN4_T4T_RECOVERY_STEP_1,
  SEN4_T4T_RECOVERY_STEP_2,
  SEN4_T4T_RECOVERY_STEP_3,
  SEN4_FIRMWARE_DOWN_CPLT_AFTER_T4T_RECOVER,

  SEN4_TIMEOUT_DISABLE_COMBO,
  SEN4_TIMEOUT_RESEND_BOOT_CMD,
} eNFC_HAL_SEN4_STATE;

/***************************************
* Structures
***************************************/
/* VS related */
typedef struct {
  eNFC_HAL_SEN4_STATE state;
} tNFC_HAL_SEN4_INFO;

#endif
#endif
