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
 *   distributed under the License is distributed on an "AS IS" BASIS,
 *   WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *   See the License for the specific language governing permissions and
 *   limitations under the License.
 *
 *   Author:
 *
 */
#include "hal_selectImage_TN_common.h"
#include <fcntl.h>

static const char * DEFAULT_CODE = "DEF";
static const char MPOS_CODE[4] = "MPS";

static const char * FIELD_NAME_FW_DIR_PATH = "FW_DIR_PATH";
static const char * FIELD_NAME_RF_DIR_PATH = "RF_DIR_PATH";
static const char * FIELD_NAME_SW_OPT_DIR_PATH = "SW_OPT_DIR_PATH";

static const char * FIELD_NAME_FW_FILE_NAME = "FW_FILE_NAME";
static const char * FIELD_NAME_RF_FILE_NAME = "RF_FILE_NAME";
static const char * FIELD_NAME_SW_OPT_FILE_NAME = "SW_OPT_FILE_NAME";

static const char * FIELD_OLD_FW_FILE = "FW_IMAGE";
static const char * FIELD_OLD_RF_FILE = "RFREG_FILE";


#define IMAGE_CODE_SIZE (3)

///////////////////////////////////

#define PROPERTY_MAX_FOR_SW_MDL_OPT 6
#define PROPERTY_UICC_IDX    0
#define PROPERTY_UICC2_IDX   1
#define PROPERTY_ESE_IDX     2
#define PROPERTY_T4TE_IDX    3
#define PROPERTY_ESIM_IDX    4
#define PROPERTY_EUICC_IDX   5

// index In sw option image
const int SW_MDL_OPT_SE_IDX = 0;

////////////////////////////////////

const int VERSION_LEN_FW = 3;
const int VERSION_LEN_RF = 5;

#define STORAGE_MAX 256
typedef struct {
  tIMAGE *selected;
  char *chip_code;
  const char *target_code;
  tIMAGE_TYPE type;
} tUPDATE_INFO;

// Temporary for adapting
static void set_chip_version(uint8_t *data, int length, tVERSION *version) {
  int i;
  for (i = 0; i < length && i < VERSION_MAX; i++) version->version[i] = *data++;
  version->length = i;
}

static tVERSION chip_fw_version;
static tVERSION chip_rf_version;
static tVERSION chip_sw_opt_version;

void select_image_set_fw_version_dual_Opt(uint8_t *data, int length) {
  set_chip_version(data, length, &chip_fw_version);
}

void select_image_set_rf_version_dual_Opt(uint8_t *data, int length) {
  set_chip_version(data, length, &chip_rf_version);
}

void select_image_set_sw_opt_version_dual_Opt(uint8_t *data, int length) {
  set_chip_version(data, length, &chip_sw_opt_version);
}


static char chip_code[IMAGE_CODE_SIZE + 1];
void select_image_set_chip_code_dual_Opt(char *code) {
  strncpy(chip_code, code, IMAGE_CODE_SIZE);
  chip_code[IMAGE_CODE_SIZE] = '\0';
  OSI_logd("Chip code is %s", chip_code);
}

// Operations for code
static char *get_chip_code(void);
static tVERSION get_chip_version(tIMAGE_TYPE type);
static const char *get_sales_code(void); /* get CSC code */

static const char *get_mPOS_code(void);
static bool is_mPOS_image(tIMAGE *image);

static char *get_storage(int type);
static char *get_image_file_name(tIMAGE *image);
static char *get_image_file(tIMAGE *image, char *from);
static char *get_image_compat_field(tIMAGE *image);
static tIMAGE *get_image(tUPDATE_INFO *info, char *from, unsigned int option);
static int load_fw_binary(tIMAGE *image, char *file_name);
static int load_rf_binary(tIMAGE *image, char *file_name);

static bool check_update(tUPDATE_INFO *info);

static bool exception_version_index(tIMAGE_TYPE type, int index);
static int version_compare(tIMAGE_TYPE type, tVERSION *ver1, tVERSION *ver2);
static tVERSION get_image_version(tIMAGE *image);

static void free_image(tIMAGE *image);

static void print_version(const char *name, tVERSION *ver);
static const char *get_default_code(void);

/****************
 * Code
 ***************/


static void nfc_vs_write_img(unsigned char* sw_option_img, int len) {
  int fileStream = open(SW_OPTION_STORAGE_NAME, O_WRONLY | O_CREAT | O_TRUNC, S_IRUSR | S_IWUSR);

  if (fileStream >= 0) {
    //unsigned short checksum = crcChecksumCompute(sw_option_img, SW_OPTION_SIZE);
    //size_t actualWrittenCrc = write(fileStream, &checksum, sizeof(checksum));
    size_t actualWrittenData = write(fileStream, sw_option_img, len);
    close(fileStream);
    OSI_loge("write sw_optionmodel size:%zu", actualWrittenData);
  } else {
    OSI_loge("err");
  }

}

void nfc_vs_dual_sw_model_update(unsigned char* sw_option_img) {
  /// check for sw model option
  if (sw_option_img == NULL) return;
  bool need_to_update = false;

  int size;
  memcpy(&size, sw_option_img + 1, sw_option_img[0]);
  uint8_t* new_sw_opt = sw_option_img + sw_option_img[0] +1 ;

  uint8_t * org_option_img = (uint8_t *)malloc((size_t)(size));
  int fileStream = open(SW_OPTION_STORAGE_NAME, O_RDONLY);
  if (fileStream >= 0) {
  //unsigned short checksum = 0;
  // read(fileStream, &checksum, sizeof(checksum));
    size_t actualReadData = read(fileStream, org_option_img, size);
    OSI_loge("read sw_optionmodel size:%zu", actualReadData);
    close(fileStream);
  } else {
    OSI_loge("need to make a sw option model");
    free(org_option_img);
    return ;
  }
  for (uint16_t cnt = 0; cnt < size; cnt++) {
    if (org_option_img[cnt] != new_sw_opt[cnt]) {
      need_to_update = true;
      break;
    }
  }

  if (need_to_update == false) {
    OSI_loge("don't need update");
  } else {
    nfc_vs_write_img(new_sw_opt, size);
  }
  free(org_option_img);
}
static void nfc_vs_load(uint8_t* default_sw_img, bool* is_need_to_check){

  uint8_t* sw_model_opt_images_in_chip = NULL;
  uint8_t* sw_default_opt = default_sw_img + default_sw_img[0] +1 ;
  bool is_difference = false;

  int size;
  memcpy(&size, default_sw_img + 1, default_sw_img[0]);
  sw_model_opt_images_in_chip = (uint8_t *)malloc(size);

  int fileStream = open(SW_OPTION_STORAGE_NAME, O_RDONLY);
  if (fileStream >= 0) {
    //unsigned short checksum = 0;
   // read(fileStream, &checksum, sizeof(checksum));
    size_t actualReadData = read(fileStream, sw_model_opt_images_in_chip, size);
    close(fileStream);
    if (actualReadData != (size_t)size) {
      OSI_loge("need to make a sw option model - read fail");
      nfc_vs_write_img(sw_default_opt, size);
      memcpy(sw_model_opt_images_in_chip, sw_default_opt, size);
      *is_need_to_check = true;
    }

  } else {
    OSI_loge("need to make a sw option model");
    nfc_vs_write_img(sw_default_opt, size);
    memcpy(sw_model_opt_images_in_chip, sw_default_opt, size);
    *is_need_to_check = true;
  }
  /// check for sw model option
  {
    char const * property_value[PROPERTY_MAX_FOR_SW_MDL_OPT] = {
          NFC_PROPERTY_SUPPORT_SIM1,
          NFC_PROPERTY_SUPPORT_SIM2,
          NFC_PROPERTY_SUPPORT_ESE1,
          NFC_PROPERTY_SUPPORT_T4TE,
          NFC_PROPERTY_SUPPORT_ESIM,
          NFC_PROPERTY_SUPPORT_EUICC,
    };
    char property_buf[PROPERTY_VALUE_MAX] = {0,};
    uint16_t support_values[PROPERTY_MAX_FOR_SW_MDL_OPT] = {0,};
    bool is_there_support_values[PROPERTY_MAX_FOR_SW_MDL_OPT];

    for (uint8_t cnt = 0; cnt < PROPERTY_MAX_FOR_SW_MDL_OPT; cnt++) {
      is_there_support_values[cnt] = false;
      nfc_hal_get_property_info(property_value[cnt], property_buf, "");
      if (strlen(property_buf)) {
        is_there_support_values[cnt] = true;
        support_values[cnt] = atoi(property_buf);
      }
    }

    {
      /**** SE configuration
       Set sw_default_opt[0x00] value for NFCEE configuration
       sw_default_opt[0x00] & 0x10 : eSIM (1: disable, 0: enable)
                                  or eUICC (0: disable, 1: enable)
       sw_default_opt[0x00] & 0x08 : T4Tnfcee (1: disable, 0: enable)
       sw_default_opt[0x00] & 0x04 : UICC2 (1: disable, 0: enable)
       sw_default_opt[0x00] & 0x02 : UICC1 (1: disable, 0: enable)
       sw_default_opt[0x00] & 0x01 : eSE (0: disable, 1: enable)
      *******/
      uint8_t option_byte = 0;
      if (is_there_support_values[PROPERTY_ESIM_IDX] == true)
        option_byte |= ((support_values[PROPERTY_ESIM_IDX] ^ 0x01) << 4);
      else if (is_there_support_values[PROPERTY_EUICC_IDX] == true)
        option_byte |= (support_values[PROPERTY_EUICC_IDX] << 4);
      else
        option_byte |= sw_default_opt[SW_MDL_OPT_SE_IDX] & 0x10;

      if (is_there_support_values[PROPERTY_T4TE_IDX] == true)
        option_byte |= ((support_values[PROPERTY_T4TE_IDX] ^ 0x01) << 3);
      else
        option_byte |= sw_default_opt[SW_MDL_OPT_SE_IDX] & 0x08;

      if (is_there_support_values[PROPERTY_UICC2_IDX] == true)
        option_byte |= ((support_values[PROPERTY_UICC2_IDX] ^ 0x01) << 2);
      else
        option_byte |= sw_default_opt[SW_MDL_OPT_SE_IDX] & 0x04;

      if (is_there_support_values[PROPERTY_UICC_IDX] == true)
        option_byte |= ((support_values[PROPERTY_UICC_IDX] ^ 0x01) << 1);
      else
        option_byte |= sw_default_opt[SW_MDL_OPT_SE_IDX] & 0x02;

      if (is_there_support_values[PROPERTY_ESE_IDX] == true)
        option_byte |= (support_values[PROPERTY_ESE_IDX] << 0);
      else
        option_byte |= sw_default_opt[SW_MDL_OPT_SE_IDX] & 0x01;

      sw_default_opt[SW_MDL_OPT_SE_IDX] = option_byte;

      OSI_logd("Set NFCEE configuration sw_opt[0x00] = 0x%x ", sw_default_opt[SW_MDL_OPT_SE_IDX]);
    }

    if (sw_model_opt_images_in_chip[SW_MDL_OPT_SE_IDX] != sw_default_opt[SW_MDL_OPT_SE_IDX]) {
      is_difference= true;
    }

  }
  if (is_difference == true) {
    *is_need_to_check = true;
  } else {
    OSI_loge("sw model same");
  }
  free(sw_model_opt_images_in_chip);
}

static char *get_storage(int type) {
 // static char ufu_storage[STORAGE_MAX]; /* UFU */
  static char sys_storage[STORAGE_MAX]; /* SYS */

  OSI_logd("Selecting %s image", (type == IMAGE_TYPE_FW) ? "FW" : "RF");

  if (type == DUAL_IMAGE_TYPE_FW) {
    if (get_config_string(FIELD_NAME_FW_DIR_PATH, sys_storage, STORAGE_MAX) > 0)
      return sys_storage;
  } else if (type == DUAL_IMAGE_TYPE_RF_REG) {
    if (get_config_string(FIELD_NAME_RF_DIR_PATH, sys_storage, STORAGE_MAX) > 0)
      return sys_storage;
  } else if (type == DUAL_IMAGE_TYPE_SW_REG) {
    if (get_config_string(FIELD_NAME_SW_OPT_DIR_PATH, sys_storage, STORAGE_MAX) > 0)
      return sys_storage;
  }
  return NULL;
}

void nfc_hal_get_sw_model_opt(uint8_t* default_sw_img, bool* is_need_to_update) {

 // OSI_logd("Enter");
  if (default_sw_img == NULL) {
    OSI_loge("need to check default model opt");
    return ;
  }
  nfc_vs_load(default_sw_img, is_need_to_update);
}
uint8_t *nfc_hal_get_update_image_dual_Opt(int type, bool force, bool* is_need_to_update) {
  tUPDATE_INFO info;
  char *sys_storage = NULL;
  uint8_t *retImage = NULL;

  OSI_logd("Enter");

  memset(&info, 0, sizeof(info));

  info.chip_code = get_chip_code();
  info.type = type;

  OSI_logd("Inform, chip code: %s", info.chip_code);
  OSI_logd(" type: %d", info.type);
  OSI_logd("Sales code: %s", get_sales_code());

  sys_storage = get_storage(type);
  info.target_code = get_sales_code();
  OSI_logd("Target code: %s", info.target_code);
  OSI_logd("Try to load sys image from %s", sys_storage);
  info.selected = get_image(&info, sys_storage, 0);

// START - exception NULL Image
  if(info.selected == NULL){
     OSI_logd("info.selected is null!");
     return NULL;
  }
// END - exception NULL Image
  if (!force && !check_update(&info)) {
#ifdef UNIT_TEST_REPORT
    print_unit_test_report(false);
#endif

    if (type == DUAL_IMAGE_TYPE_FW) {
      free_image(info.selected);
      return NULL;
    } else {
      retImage = info.selected->binary;
      free(info.selected);
      return retImage;
    }
  }

  OSI_logd("Need to update image");
  retImage = info.selected->binary;
  free(info.selected);
  *is_need_to_update = true;
  return retImage;
}


static char *get_chip_code(void) {
  // Temporary data
  // TODO: add get fw version to fw module
  return chip_code;
}

static tVERSION get_chip_version(tIMAGE_TYPE type) {
  tVERSION version;
  memset(&version, 0, sizeof(version));

  if (type == DUAL_IMAGE_TYPE_FW) {
    // Temporary data
    // TODO: add get fw version to fw module
    return chip_fw_version;
  } else if (type == DUAL_IMAGE_TYPE_RF_REG) {
    // TODO: add get fw version to rf module
    return chip_rf_version;
  } else if (type == DUAL_IMAGE_TYPE_SW_REG) {
    return chip_sw_opt_version;
  }

  return version;
}

static const char *get_default_code(void) { return DEFAULT_CODE; }

static const char *get_sales_code(void) {
  static char sales_code[PROPERTY_VALUE_MAX] = {0,};

  if (nfc_hal_get_property_info(NFC_PROPERTY_DYNAMIC_FW_LOADING, sales_code, "") == true) {
    OSI_logd("nfc.fw.dfl: %s", sales_code);
  }

  if (strlen(sales_code) == 0) return get_default_code();

  return sales_code;
}

static const char *get_mPOS_code(void) { return MPOS_CODE; }

static bool is_mPOS_image(tIMAGE *image) {
  if (image == NULL || image->code == NULL) return false;
  return (memcmp(image->code, MPOS_CODE, sizeof(MPOS_CODE)) == 0);
}

static char *get_image_file_name(tIMAGE *image) {
  static char file_name[50] = {
      0,
  };

  if (image->type == DUAL_IMAGE_TYPE_FW) {
    get_config_string(FIELD_NAME_FW_FILE_NAME, file_name, sizeof(file_name));
  } else if (image->type == DUAL_IMAGE_TYPE_RF_REG) {
    get_config_string(FIELD_NAME_RF_FILE_NAME, file_name, sizeof(file_name));
  } else if (image->type == DUAL_IMAGE_TYPE_SW_REG) {
    get_config_string(FIELD_NAME_SW_OPT_FILE_NAME, file_name, sizeof(file_name));
  }

  return file_name;
}

static char *get_image_compat_field(tIMAGE *image) {

  if (image->type == DUAL_IMAGE_TYPE_FW)
    return (char *) FIELD_OLD_FW_FILE;
  else if (image->type == DUAL_IMAGE_TYPE_RF_REG)
    return (char *) FIELD_OLD_RF_FILE;
  else if (image->type == DUAL_IMAGE_TYPE_SW_REG)
    return (char *) NULL;

  return NULL;
}

static char *get_image_file(tIMAGE *image, char *from) {
  static char file_path[256] = {
      0,
  };  // FILE path max
  char *file_name = NULL;
  char *compat_old_field = NULL;
  struct stat attrib;

  if (from != NULL) {
    file_name = get_image_file_name(image);

    // Looking at sub-directory (Single SKU)
    if (image->code != get_default_code()) {
      strncpy(file_path, from, sizeof(file_path) - 1);
      strncat(file_path, "/", 1);
      strncat(file_path, image->code, IMAGE_CODE_SIZE);
      strncat(file_path, "/", 1);
      strncat(file_path, file_name, sizeof(file_path) - strlen(file_path) - 1);

      if (stat(file_path, &attrib) == 0) return file_path;

      // if the file in sub-directory is not exist then set the code to default
      image->code = get_default_code();
    }

    // Looking at default root directory of storage
    strncpy(file_path, from, sizeof(file_path) - 1);
    strncat(file_path, "/", 1);
    strncat(file_path, file_name, sizeof(file_path) - strlen(file_path) - 1);
    if (stat(file_path, &attrib) == 0) return file_path;

    OSI_logd("File is not exist: %s", file_path);
  }

  // support old version configuration (HAL 2.0 conf)
  compat_old_field = get_image_compat_field(image);
  OSI_logd("Try to open old version field name [%s]", compat_old_field);
  if (compat_old_field != NULL &&
      get_config_string(compat_old_field, file_path, sizeof(file_path)) > 0) {
    image->code = get_default_code();
    return file_path;
  }

  return NULL;
}

static int load_fw_binary(tIMAGE *image, char *file_name) {
  FILE *file;
  int binary_length;
  size_t ret;
  OSI_logd("Open: %s(%s)", file_name, image->code);
  if ((file = fopen(file_name, "rb")) == NULL) {
    OSI_loge("Failed to open F/W file (file: %s)", file_name);
    return -1;
  }

  // Get image size
  fseek(file, 0, SEEK_END);

  binary_length = ftell(file);

  if (binary_length <= 0) goto err_alloc;

  fseek(file, 0, SEEK_SET);
  image->binary_length = (unsigned int)binary_length;
  image->binary = (uint8_t *)malloc(image->binary_length);

  if (image->binary == NULL) goto err_alloc;

  // Read binary
  ret = fread(image->binary, image->binary_length, 1, file);
  if (ret <= 0) goto err_read;

  fclose(file);
  return image->binary_length;

err_read:
  free(image->binary);
  image->binary = NULL;
err_alloc:
  fclose(file);
  return -1;
}

static int load_sw_opt_binary(tIMAGE *image, char *file_name) {
  int prop_header_size;
  int binary_length;
  if (image == NULL || file_name == NULL) return 0;
    prop_header_size = sizeof(image->binary_length) + 1;

  // TODO: tIMAGE structure should be move to upper layer header
  image->binary = (uint8_t *)malloc((size_t)(1024 + prop_header_size));  // + length info
  if (image->binary != NULL) {
    binary_length =
      nfc_hal_option_get_reg_dual_Opt(image->binary + prop_header_size, file_name);

    if (binary_length < 0) {
      free(image->binary);
      return -1;
    }
    image->binary_length = binary_length;
    memcpy(image->binary + 1, &image->binary_length,
           sizeof(image->binary_length));
    image->binary[0] = sizeof(image->binary_length);

    {
      /* For compativity old enviroment of system. ( > N8x)
       * Overwrite the register id to image's code */
      nfc_hal_sw_set_id_dual_Opt(image->binary + prop_header_size, image->binary_length,(uint8_t *)
                                 image->code);
    }
  }
  return image->binary_length;
}
static int load_rf_binary(tIMAGE *image, char *file_name) {
  int prop_header_size;
  int binary_length;

  if (image == NULL || file_name == NULL) return 0;

  prop_header_size = sizeof(image->binary_length) + 1;

  // TODO: tIMAGE structure should be move to upper layer header
  image->binary = (uint8_t *)malloc(
      (size_t)(4 * 1024 + prop_header_size));  // + length info
  if (image->binary != NULL) {
    binary_length =
        nfc_hal_option_get_reg_dual_Opt(image->binary + prop_header_size, file_name);

    if (binary_length < 0) {
      free(image->binary);
      return -1;
    }
    image->binary_length = binary_length;

    memcpy(image->binary + 1, &image->binary_length,
           sizeof(image->binary_length));
    image->binary[0] = sizeof(image->binary_length);

  }

  return image->binary_length;
}

static tIMAGE *get_image(tUPDATE_INFO *info, char *from, unsigned int option) {
  char *image_file;
  tIMAGE *new_image = NULL;

  if (info == NULL) return NULL;

  new_image = (tIMAGE *)malloc(sizeof(tIMAGE));

  if (new_image != NULL) {
    memset(new_image, 0, sizeof(tIMAGE));

    new_image->type = info->type;
    new_image->code = info->target_code;
    new_image->option = option;
    image_file = get_image_file(new_image, from);
    if (image_file == NULL) {
      OSI_loge("Failed to find image file (%p)", new_image);
      free(new_image);
      return NULL;
    }

    if (info->type == DUAL_IMAGE_TYPE_FW) {
      if (load_fw_binary(new_image, image_file) < 0) {
        OSI_loge("Failed to load FW image!");
        free(new_image);
        return NULL;
      }
    }
    else if (info->type == DUAL_IMAGE_TYPE_RF_REG) {
      if (load_rf_binary(new_image, image_file) < 0) {
        OSI_loge("Failed to load RF image!");
        free(new_image);
        return NULL;
      }
    }
    else if (info->type == DUAL_IMAGE_TYPE_SW_REG) {
      if (load_sw_opt_binary(new_image, image_file) < 0) {
        OSI_loge("Failed to load sw image!");
        free(new_image);
        return NULL;
      }
    }
  }
  OSI_logd("Success get image: %p", new_image);

  return new_image;
}

static bool exception_version_index(tIMAGE_TYPE type, int index) {
  if (type == IMAGE_TYPE_FW) {
    switch (index) {
      case 1:  // Customer key index.
        return true;
    }
  }
  return false;
}

static int version_compare(tIMAGE_TYPE type, tVERSION *ver1, tVERSION *ver2) {
  int index;
  int ret = 0;

  if (ver1 == NULL || ver2 == NULL) return 0;

  for (index = 0; index < ver1->length && ret == 0; index++) {
    if (exception_version_index(type, index)) continue;

    ret = ver1->version[index] - ver2->version[index];
  }
  return ret;
}

static tVERSION get_image_version(tIMAGE *image) {
  tVERSION ver;
  uint8_t *p = NULL;

  memset(&ver, 0, sizeof(tVERSION));

  if (image == NULL || image->binary == NULL) return ver;

  if (image->type == DUAL_IMAGE_TYPE_FW) {
    ver.length = VERSION_LEN_FW;
    memcpy(ver.version, image->binary + 0x10, VERSION_LEN_FW);
    OSI_logd("FW version: (%p) %x.%x.%x", image, ver.version[0], ver.version[1],
             ver.version[2]);
  } else if (image->type == DUAL_IMAGE_TYPE_RF_REG) {
    ver.length = VERSION_LEN_RF;
    // p = image->binary + image->binary_length - 16; // Get meta data
    p = image->binary + 1 + sizeof(image->binary_length);
    p += image->binary_length - 16;
    p += (uint8_t)5;  // Move to version

    memcpy(ver.version, p, VERSION_LEN_RF);
    OSI_logd("RF version: (%p) %d/%d/%d/%d.%d.%d", image,
             (ver.version[0] >> 4) + 14, ver.version[0] & 0xF, ver.version[1],
             ver.version[2], ver.version[3], ver.version[4]);
  } else if (image->type == DUAL_IMAGE_TYPE_SW_REG) {
    ver.length = VERSION_LEN_RF;
    // p = image->binary + image->binary_length - 16; // Get meta data
    p = image->binary + 1 + sizeof(image->binary_length);
    p += image->binary_length - 16;
    p += (uint8_t)5;  // Move to version

    memcpy(ver.version, p, VERSION_LEN_RF);
    OSI_logd("SW version: (%p) %d/%d/%d/%d.%d.%d", image,
             (ver.version[0] >> 4) + 14, ver.version[0] & 0xF, ver.version[1],
             ver.version[2], ver.version[3], ver.version[4]);
  }

  return ver;
}

static bool check_update(tUPDATE_INFO *info) {
  tVERSION ver_chip, ver_image;
  int update_mode = 0;

  if (info == NULL || info->selected == NULL) return false;

  if (info->chip_code == NULL) {
    OSI_logd("Cannot find chip code");
    return (info->selected != NULL);
  }

  ver_chip = get_chip_version(info->type);
  ver_image = get_image_version(info->selected);
#ifdef UNIT_TEST_REPORT
  ver_chip.utr_flag = UTR_FLAG_CHIP;
  ver_image.utr_flag = UTR_FLAG_SYS;
#endif

  print_version("Chip version ", &ver_chip);
  print_version("Image version ", &ver_image);
  OSI_logd("Sales code [Chip: %s, FW Image: %s, CSC: %s]", info->chip_code, info->selected->code, get_sales_code());

  // Get update mode option
  if (get_config_int(cfg_name_table[CFG_UPDATE_MODE], &update_mode)) {
    OSI_logd("Update mode is %d", update_mode);
    if (update_mode >= 2)  // force update
    {
      OSI_logd("Force update by config option!");
      return true;
    }
  }

  /*
   * (image == mPOS) && (chip != mPOS): Update image  (mPOS image is only
   * selected in mPOS mode)
   * (image != chip) && (chip != CSC) : Update image  (It means image is CSC or
   * default)
   * (image != chip) && (chip == CSC) : Do not update (It means image is not
   * CSC)
   * in other case system need to check version
   */

  if (is_mPOS_image(info->selected) && memcmp(info->chip_code, get_mPOS_code(), IMAGE_CODE_SIZE))
    return true;

  if (memcmp(info->chip_code, info->selected->code, IMAGE_CODE_SIZE) != 0) {
    OSI_logd("chip code and selected code is different");
    if (memcmp(info->chip_code, get_sales_code(), IMAGE_CODE_SIZE) != 0) {
      OSI_logd("chip code and sales code is different");
      return true;
    }
    else if (memcmp(get_default_code(), get_sales_code(), IMAGE_CODE_SIZE) != 0 && info->type == DUAL_IMAGE_TYPE_SW_REG) { // need to review...
      OSI_logd("chip code[%s] and sales code[%s] is different", get_default_code(), get_sales_code());
      nfc_hal_sw_set_id_dual_Opt(info->selected->binary + (sizeof(info->selected->binary_length) + 1), info->selected->binary_length, (uint8_t *) info->selected->code);
      return true;
    }
  }

  // By version check option from configuration
  if (update_mode == 0)
    return (version_compare(info->type, &ver_chip, &ver_image) != 0);
  return (version_compare(info->type, &ver_chip, &ver_image) < 0);
}

static void free_image(tIMAGE *image) {
  if (image != NULL) {
    if (image->binary != NULL) free(image->binary);

    free(image);
  }
}


static void print_version(const char *name, tVERSION *ver) {
  char printBuffer[100], *p;
  int i;
  p = printBuffer;

  for (i = 0; i < ver->length; i++) p += (uint8_t)sprintf(p, "0x%02x.", ver->version[i]);

  OSI_logd("%s: %s", name, printBuffer);
}
