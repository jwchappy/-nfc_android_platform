/*
 *    Copyright (C) 2016 SAMSUNG S.LSI
 *
 *   Licensed under the Apache License, Version 2.0 (the "License");
 *   you may not use this file except in compliance with the License.
 *   You may obtain a copy of the License at:
 *
 *   http://www.apache.org/licenses/LICENSE-2.0
 *
 *   Unless required by applicable law or agreed to in writing, software
 *   distributed under the License is distributed on n "S IS" BASIS,
 *   WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *   See the License for the specific language governing permissions and
 *   limitations under the License.
 *
 *   Author: Woonki Lee <woonki84.lee@samsung.com>
 *   Version: 2.1
 *
 */

#include <errno.h>
#include <malloc.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

#include "hal.h"
#include "osi.h"
#include "util.h"

static const char MAGIC_NUMBER[] = {0x53, 0x52, 0x6F, 0x62};
// RF register - special information length
const uint8_t RFREG_META_FW_VERSION_LENGTH = 2;
const uint8_t RFREG_META_PROJECT_NO_LENGTH = 1;
const uint8_t RFREG_META_RF_VERSION_LENGTH = 2;
const uint8_t RFREG_META_BUILD_TIME_LENGTH = 5;
const uint8_t RFREG_META_BRANCH_NO_LENGTH = 1;
const uint8_t RFREG_META_MINOR_VERSION_LENGTH = 1;
const uint8_t RFREG_META_TARGET_INFOR_LENGTH = 3;
const uint8_t RFREG_META_DATA_LENGTH = 16;

// RF register - special information address
const uint8_t RFREG_META_FW_VERSION = 0;
const uint8_t RFREG_META_PROJECT_NO = RFREG_META_FW_VERSION + RFREG_META_FW_VERSION_LENGTH;
const uint8_t RFREG_META_RF_VERSION = RFREG_META_PROJECT_NO + RFREG_META_PROJECT_NO_LENGTH;
const uint8_t RFREG_META_BUILDTIME = RFREG_META_RF_VERSION + RFREG_META_RF_VERSION_LENGTH;
const uint8_t RFREG_META_BRANCH_NO = RFREG_META_BUILDTIME + RFREG_META_BUILD_TIME_LENGTH;
const uint8_t RFREG_META_MINOR_VERSION = RFREG_META_BRANCH_NO + RFREG_META_BRANCH_NO_LENGTH;
const uint8_t RFREG_META_TARGET_INFOR = RFREG_META_MINOR_VERSION + RFREG_META_MINOR_VERSION_LENGTH;

// RF one binary field's length;
const size_t RFONE_MAGIC_NUMBER_LENGTH = sizeof(MAGIC_NUMBER);
const uint8_t RFONE_FILE_SIZE_LENGTH = 4;
const uint8_t RFONE_VERSION_LENGTH = 6;
const uint8_t RFONE_OPTION_LENGTH = 1;
const uint8_t RFONE_COUNT_LENGTH = 1;
const uint8_t RFONE_BASE_REG_SIZE_LENGTH = 2;
const uint8_t RFONE_DELTA_ID_LENGTH = 3;

// RF one binary field's address;
const uint8_t RFONE_MAGIC_NUMBER = 0;
const uint8_t RFONE_FILE_SIZE = RFONE_MAGIC_NUMBER + RFONE_MAGIC_NUMBER_LENGTH;
const uint8_t RFONE_VERSION = RFONE_FILE_SIZE + RFONE_FILE_SIZE_LENGTH;
const uint8_t RFONE_OPTION = RFONE_VERSION + RFONE_VERSION_LENGTH;
const uint8_t RFONE_COUNT = RFONE_OPTION + RFONE_OPTION_LENGTH;
const uint8_t RFONE_BASE_REG_SIZE = RFONE_COUNT + RFONE_COUNT_LENGTH;

typedef struct {
  // common fields
  FILE *file;
  int file_size;
  bool is_one_binary;

  // Only for one binary fields
  struct {
    uint8_t file_version[RFONE_VERSION_LENGTH];
    uint8_t file_options[RFONE_OPTION_LENGTH];
    int delta_count;
    int reg_size;
    int reg_start_addr;
    int delta_start_addr;
  };
} tNFC_RF_BINARY;

typedef struct {
  uint8_t id[RFONE_DELTA_ID_LENGTH];
  int count;
  int final_size;
  int alr_start_addr;
} tNFC_RFONE_DELTA;

// Utilities
static inline int copy_stream_to_int(uint8_t *stream, const int length);

// Register handle
static uint8_t *get_meta_data(uint8_t *reg, int size);
static void set_id_to_sw_reg(uint8_t *reg, int size, uint8_t *id);

// File operations
static FILE *find_and_open_rf_reg(const char *file_name);
static tNFC_RF_BINARY get_binary_information(FILE *file);
static bool fill_one_binary_base_register(tNFC_RF_BINARY *binary,
                                          uint8_t *buffer, int buffer_size);

// Get file information
static int get_file_size(uint8_t *binary);
static bool get_version(uint8_t *binary, uint8_t *buffer);
static bool get_option(uint8_t *binary, uint8_t *buffer);
static int get_count(uint8_t *binary);
static int get_base_reg_size(uint8_t *binary);
static bool get_base_reg(uint8_t *binary, uint8_t *buffer, const uint8_t size);
static bool check_magic_number(uint8_t *binary);
static bool check_file_size(uint8_t *binary, const int size);
static bool check_one_binary(uint8_t *binary, const int file_size);


void nfc_hal_sw_set_id_dual_Opt(uint8_t *reg, int size, uint8_t *id) {
  set_id_to_sw_reg(reg, size, id);
}
// End temp

// APIs
int nfc_hal_option_get_reg_dual_Opt(uint8_t *reg_buffer, const char* file_name) {
  tNFC_RF_BINARY binary;
  FILE *file;
  /*uint8_t alr_header[RFONE_ALR_HEADER_SIZE] = {
      0,
  }; */

  if (reg_buffer == NULL) return -1;

  if ((file = find_and_open_rf_reg(file_name)) == NULL) {
    OSI_loge("Cannot open rf register file!!");
    return -1;
  }

  binary = get_binary_information(file);
  OSI_logd("file size: %d", binary.file_size);
  OSI_logd("file name: %s", file_name); //[CONV_NFC] 190704

  {
    OSI_logd("This is normal rf register file");
    if (fseek(file, 0, SEEK_SET) < 0) goto fail;

    if (fread(reg_buffer, 1, binary.file_size, file) !=
        (size_t)binary.file_size)
      goto fail;

    binary.reg_size = binary.file_size;
    //is_default = false;
  }

  // Set ID to META data
  OSI_logd("Write ID to meta data");
  //  if( is_RFOption == false )
   ///  set_id_to_rf_reg(reg_buffer, binary.reg_size, tmp_reg_id); //don't need to check

  fclose(file);
  return binary.reg_size;
fail:
  OSI_loge("failed to get RF register set");
  fclose(file);
  return -1;
}

/****************************
 * Utilities
 ***************************/
static inline int copy_stream_to_int(uint8_t *stream, const int length) {
  int i, ret;
  if (stream == NULL || length > 4 || length < 0) return 0;

  ret = 0;
  for (i = 0; i < length; i++) ret += (stream[i] << (8 * (length - 1 - i)));

  return ret;
}

/****************************
 * Register handle
 ***************************/
static uint8_t *get_meta_data(uint8_t *reg, int size) {
  return reg + (size - RFREG_META_DATA_LENGTH);
}

static void set_id_to_sw_reg(uint8_t *reg, int size, uint8_t *id) {
  uint8_t *meta = NULL;
  if (reg == NULL || size < RFREG_META_DATA_LENGTH || id == NULL) return;

  meta = get_meta_data(reg, size);
  memcpy(meta + RFREG_META_TARGET_INFOR, id, RFREG_META_TARGET_INFOR_LENGTH);
}

/****************************
 * File operations
 ***************************/
static FILE *find_and_open_rf_reg(const char *file_name) {
  FILE *file;
  struct stat attrib;
  // char file_name[256];

  // get rf reg
  /*
  if (!get_config_string(cfg_name_table[CFG_RFREG_FILE], file_name,
  sizeof(file_name)))
      return NULL;
  */

  // is exist
  if (stat(file_name, &attrib) != 0) return NULL;

  // Open RF binary
  if ((file = fopen(file_name, "rb")) == NULL) return NULL;

  return file;
}

static tNFC_RF_BINARY get_binary_information(FILE *file) {
  tNFC_RF_BINARY new_binary;

  memset(&new_binary, 0, sizeof(new_binary));

  if (file == NULL) return new_binary;

  new_binary.file = file;

  // Get header information
  if (fseek(file, 0, SEEK_SET) < 0) return new_binary;


  // Get size
  if (fseek(file, 0, SEEK_END) < 0) return new_binary;
  new_binary.file_size = (int)ftell(file);

  return new_binary;
}

__attribute__ ((unused)) static bool fill_one_binary_base_register(tNFC_RF_BINARY *binary,
                                          uint8_t *buffer, int buffer_size) {
  if (binary == NULL || binary->file == NULL || binary->is_one_binary == false)
    return false;

  if (buffer_size < binary->reg_size) return false;

  if (fseek(binary->file, binary->reg_start_addr, SEEK_SET) >= 0)
    if (fread(buffer, 1, binary->reg_size, binary->file) ==
        (size_t)binary->reg_size)
      return true;

  return false;
}

/****************************
 * Get file informations
 ***************************/
static int get_file_size(uint8_t *binary) {
  return copy_stream_to_int(binary + RFONE_FILE_SIZE, RFONE_FILE_SIZE_LENGTH);
}

__attribute__ ((unused)) static bool get_version(uint8_t *binary, uint8_t *buffer) {
  if (binary == NULL || buffer == NULL) return false;

  memcpy(buffer, binary + RFONE_VERSION, RFONE_VERSION_LENGTH);
  return true;
}

__attribute__ ((unused)) static bool get_option(uint8_t *binary, uint8_t *buffer) {
  if (binary == NULL || buffer == NULL) return false;

  memcpy(buffer, binary + RFONE_OPTION, RFONE_OPTION_LENGTH);
  return true;
}

__attribute__ ((unused)) static int get_count(uint8_t *binary) {
  if (binary == NULL) return -1;

  return (int)binary[RFONE_COUNT];
}

static int get_base_reg_size(uint8_t *binary) {
  return copy_stream_to_int(binary + RFONE_BASE_REG_SIZE,
                            RFONE_BASE_REG_SIZE_LENGTH);
}

__attribute__ ((unused)) static bool get_base_reg(uint8_t *binary, uint8_t *buffer, const uint8_t size) {
  int len;
  if (binary == NULL || buffer == NULL) return false;

  len = get_base_reg_size(binary);
  if (size < get_base_reg_size(binary)) return false;

  memcpy(buffer, binary + RFONE_BASE_REG_SIZE, len);
  return true;
}

static bool check_magic_number(uint8_t *binary) {
  int addr = RFONE_MAGIC_NUMBER;
  int i;

  if (binary == NULL) return false;

  for (i = 0; i < (int)RFONE_MAGIC_NUMBER_LENGTH; i++) {
    if (MAGIC_NUMBER[i] != binary[addr + i]) return false;
  }
  return true;
}

static bool check_file_size(uint8_t *binary, const int size) {
  if (binary == NULL) return false;

  if (get_file_size(binary) != size) return false;
  return true;
}

__attribute__ ((unused)) static bool check_one_binary(uint8_t *binary, const int file_size) {
  if (binary != NULL)
    if (check_magic_number(binary))
      if (check_file_size(binary, file_size)) return true;

  return false;
}
