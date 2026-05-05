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

#include "hal_sen4.h"
#ifdef CONFIG_COLDRESET

int ese_delay = 0;
int cp_triger_type = 0;
int cp_default_type = 0;
int isColdreset_support = 0;
int ap_coldreset_enable = 0;
int cp_coldreset_enable = 0;

bool T4T_PROP_SEND_FLAG;    //T4T_PROP_SEND_FLAG is true? store t4t backup data
int  T4T_PROP_SEND_STEP;
bool T4T_PROP_RECOVER_FLAG;//Recover flag is true? don't send data
uint8_t T4T_PROP_DATA1[0xC8+2] = {0,0,};
uint8_t T4T_PROP_DATA2[0xC8+2] = {0,1,};
uint8_t T4T_PROP_DATA3[0x70+2] = {0,2,};
uint8_t * p_t4t_prop_data_arr[4] = { 0, T4T_PROP_DATA1, T4T_PROP_DATA2, T4T_PROP_DATA3};
uint8_t T4T_PROP_DATA_SIZE[4] = { 0, sizeof(T4T_PROP_DATA1), sizeof(T4T_PROP_DATA2), sizeof(T4T_PROP_DATA3) };

// 0'byte is write command (0:write, 1:read)
// 1'byte is index
// 2~202'byte payload
uint8_t T4T_PROP_DATA_LENGTH[4] = { 0, };

int t4t_recovery_error_type = 0;

const char *t4t_recovery_error_log[5] = {"NONE","T4T_RECOVERY_SENDED","T4T_RECOVERY_RECEIVED", "T4T_RECOVERY_ERROR_TYPE_BIGDATA", "T4T_RECOVERY_ERROR_TYPE_NOT_SUPPORT_VERSION"};


#define FILENAME_NFC_T4T_DATA "/data/vendor/nfc/t4t_data"
#define MAX_FILENAME 40
#define T4T_RECOVERY_MAX_RETRY 10

int isEseCrashed = 0;

uint8_t sen4_boot_command[10] = {0,};
uint8_t sen4_boot_command_size = 0;
uint8_t bl_data[10] = {0x00,};
size_t ret = 0;

tNFC_HAL_FW_BL_INFO _bl;
tNFC_HAL_FW_BL_INFO * p_bl;
tNFC_HAL_MSG *sen4_msg;


size_t set_config_for_sen4() {
  size_t ret = 5;

  if (!get_config_int("ESE_DELAY", &ese_delay))
    ese_delay = wakeup_delay;

  if (!get_config_int("CP_TRIGGER_TYPE", &cp_triger_type))
    cp_triger_type = DEF_CP_TRIGGER_TYPE;

  if (!get_config_int("CP_DEFAULT_TYPE", &cp_default_type))
    cp_default_type = DEF_CP_DEFAULT_TYPE;

  if (!get_config_int("COLDRESET_SUPPORT", &isColdreset_support))
    isColdreset_support = DEF_COLDRESET_SUPPORT;

  sen4_boot_command[0] = ese_delay>>8; //Bootloader available to receive ese_delay value up to 16bit (BIG ENDIAN)
  sen4_boot_command[1] = ese_delay;

  sen4_boot_command[2] = cp_triger_type;
  sen4_boot_command[3] = cp_default_type;
  sen4_boot_command[4] = isColdreset_support;

  if (get_config_int("AP_COLDRESET_ENABLE", &ap_coldreset_enable)) {
    sen4_boot_command[5] = ap_coldreset_enable;
    ret++;
  }

  if (get_config_int("CP_COLDRESET_ENABLE", &cp_coldreset_enable)) {
    sen4_boot_command[6] = cp_coldreset_enable;
    ret++;
  }

  if (ret != 5 && ret != 7){
    OSI_loge("Invalid boot_command length %zu. Please check nfc config file(libnfc-sec-vendor.conf)", ret);
  }

  return ret;
}

bool isSEN4_4_Bootloader(){//Need to SEN4 workaround
  bool ret = false;
  tNFC_HAL_FW_BL_INFO *bl = &nfc_hal_info.fw_info.bl_info;
  OSI_logd("%x %x %x %x",bl->version[0], bl->version[1], bl->version[2], bl->version[3]);
  if(bl->version[0] == SNFC_N84)
    if(bl->version[3] >= 0x03){
      OSI_logd("Need to SEN4 03-04 bootloader workaround");
      ret = true;
    }

  if(bl->product >= SNFC_SN4V) {
    if(bl->product == SNFC_SN4V && bl->version[3] < 0x0B) {
      OSI_logd("SN4V Cold-reset by using SEN4 flow not support");
      ret = false;
    } else {
      OSI_logd("Cold-reset flow");
      ret = true;
    }
  }
  return ret;
}

bool checkT4TrecoverySkip(){//Check whether T4T recovery is necessary
  bool ret = true;
  tNFC_HAL_FW_BL_INFO *bl = &nfc_hal_info.fw_info.bl_info;
  OSI_logd("%x %x %x %x",bl->version[0], bl->version[1], bl->version[2], bl->version[3]);
  if((bl->version[0] >= SNFC_SEN6)||
      (bl->version[0] >= SNFC_N84 && bl->version[3] >= 0x06)){
    OSI_logd("Does not need to recover T4T, checked bl and chipset");
    ret = false;
  }
  return ret;
}

int retry_store_t4t_data_length(){
  int ret = -1;
  int retry_cnt = 0;
  while(ret != 0 && retry_cnt < T4T_RECOVERY_MAX_RETRY){
    ret = store_t4t_data_length();
    if(ret){
      OSI_delay(10); //fopen retry guard time
    }
    OSI_loge("ret(%d) = store_t4t_data_length(), retry_cnt:%d",ret, retry_cnt);
    retry_cnt++;
  }
  return ret;
}

int store_t4t_data_length(){
  char file_name[MAX_FILENAME] = {0};
  FILE *fd;

  sprintf(file_name, "%s%s", FILENAME_NFC_T4T_DATA, "_length");//store length array
  OSI_loge("file_name = %s", file_name);
  fd = fopen(file_name, "w+");
  if (fd != NULL) {
    fwrite(T4T_PROP_DATA_LENGTH, sizeof(T4T_PROP_DATA_LENGTH), 1, fd);
  } else {
    return -1;
  }
  fclose(fd);
  return 0;
}

void load_t4t_file_length(){
  char file_name[MAX_FILENAME] = {0};
  int fd;
  size_t ret;

  sprintf(file_name, "%s%s", FILENAME_NFC_T4T_DATA, "_length");//restore t4t length array
  OSI_loge("file_name = %s", file_name);
  fd = open(file_name, O_RDONLY);
  if (fd < 0) {
    OSI_loge("%s : fail to get FD - file_name = %s", __func__, file_name);
    return;
  }
  ret = read(fd, T4T_PROP_DATA_LENGTH, sizeof(T4T_PROP_DATA_LENGTH));
  if(ret == -1)
  {
    OSI_loge("%s read error", __func__);
  }
  memset(file_name, 0x00 , MAX_FILENAME);
  close(fd);
}


void clear_t4t_length_data_file(){
  char file_name[MAX_FILENAME] = {0};
  FILE *fd;
  sprintf(file_name, "%s%s", FILENAME_NFC_T4T_DATA, "_length");//store length array
  for(int i = 0; i<=3; i++)
    T4T_PROP_DATA_LENGTH[i] = 0;
  OSI_loge("file_name = %s", file_name);
  fd = fopen(file_name, "w+");
  if (fd != NULL) {
    fwrite(T4T_PROP_DATA_LENGTH, sizeof(T4T_PROP_DATA_LENGTH), 1, fd);
  } else {
    return;
  }
  fclose(fd);
}

int store_t4t_data(int RECOVER_STEP){
  char file_name[MAX_FILENAME] = {0};
  FILE *fd;

  sprintf(file_name, "%s%d", FILENAME_NFC_T4T_DATA, RECOVER_STEP);//store first data
  OSI_loge("file_name = %s", file_name);
  fd = fopen(file_name, "w+");
  if (fd != NULL) {
    fwrite(p_t4t_prop_data_arr[RECOVER_STEP], (size_t) T4T_PROP_DATA_SIZE[RECOVER_STEP], 1, fd);
  } else {
    return -1;
  }
  fclose(fd);
  return 0;
}

int retry_store_t4t_data(int RECOVER_STEP){
  int ret = -1;
  int retry_cnt = 0;
  while(ret != 0 && retry_cnt < T4T_RECOVERY_MAX_RETRY){
    ret = store_t4t_data(RECOVER_STEP);
    if(ret){
      OSI_delay(10); //fopen retry guard time
    }
    OSI_loge("ret(%d) = store_t4t_data(STEP:%d), retry_cnt:%d",ret,RECOVER_STEP, retry_cnt);
    retry_cnt++;
  }
  return ret;
}

void load_t4t_file(int STEP){
  char file_name[MAX_FILENAME] = {0};
  int fd;

  sprintf(file_name, "%s%d", FILENAME_NFC_T4T_DATA, STEP);//restore first t4t data
  OSI_loge("file_name = %s", file_name);
  fd = open(file_name, O_RDONLY);
  if (fd < 0) {
    OSI_loge("%s : fail to get FD - file_name = %s", __func__, file_name);
    T4T_PROP_DATA_LENGTH[0] = 0; // loaded t4t data is null
    return;
  }
  size_t ret =  read(fd, p_t4t_prop_data_arr[STEP], (size_t) T4T_PROP_DATA_SIZE[STEP]);
  if(ret == -1)
  {
    OSI_loge("%s read error", __func__);
  }

  memset(file_name, 0x00 , MAX_FILENAME);
  close(fd);
}
#endif
