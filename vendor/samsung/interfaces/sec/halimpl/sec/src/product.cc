#include "hal.h"
#include "product.h"

/* Products information */
struct _sproduct_info _product_info[] = {
  {SNFC_N3,   0x10, "S3FRNR3"},
  {SNFC_N5,   0x10, "S3FWRN5"},
  {SNFC_N5P,  0x20, "S3FWRN5P"},
  {SNFC_N7,   0x30, "S3FWRN7"},
  {SNFC_N74,  0x50, "S3NRN74"},
  {SNFC_N8,   0x30, "S3FWRN8"},
  {SNFC_N81,  0x40, "S3FWRN81"},
  {SNFC_N82,  0x40, "S3NRN82"},
  {SNFC_N84,  0x40, "S3FWRN84"},
  {SNFC_SEN4, 0x60, "S3NSEN4"},
  {SNFC_RN4V, 0x60, "RN4V"},
  {SNFC_SN4V, 0x60, "SN4V"},
  {SNFC_SEN6, 0x70, "SEN6"},
  {SNFC_SEN6_91, 0x70, "SEN6"},
  {SNFC_SN6VP, 0x70, "SN6VP"},
  {SNFC_SN6H, 0x70, "SN6H"},
  {SNFC_RN6H, 0x70, "RN6H"}
};

uint8_t _n3_bl_ver_list[][6]= {
    // 4 bytes of version, 1 bytes of product, 1 bytes of base address
  {0x00, 0x00, 0x00, 0x00, SNFC_UNKNOWN, 0x80},
  {0x05, 0x00, 0x03, 0x00, SNFC_N3, 0x80}
};

uint8_t _n5_bl_ver_list[][6] = {
  {0x00, 0x00, 0x00, 0x00, SNFC_UNKNOWN, 0x50},
  {0x05, 0x00, 0x00, 0x00, SNFC_N5_5_0_0_0, 0x50},
  {0x05, 0x00, 0x00, 0x01, SNFC_N5_5_0_0_1, 0x30},
  {0x05, 0x00, 0x00, 0x02, SNFC_N5_5_0_x_2, 0x30},
  {0x05, 0x00, 0x00, 0x03, SNFC_N5P_5_0_x_3, 0x30},
  {0x05, 0x00, 0x00, 0x05, SNFC_N5P_5_0_x_5, 0x30},
  {0x05, 0x00, 0x00, 0x07, SNFC_N5P_5_0_x_7, 0x30}
};

uint8_t _n7_bl_ver_list[][6] = {
  {0x00, 0x00, 0x00, 0x00, SNFC_UNKNOWN, 0x30},
  {0x07, 0x00, 0x00, 0x00, SNFC_N7, 0x30},
  {0x07, 0x00, 0x00, 0x00, SNFC_N7_7_0_0_x, 0x30},
  {0x74, 0x00, 0x00, 0x00, SNFC_N74, 0x20},
  {0x74, 0x00, 0x00, 0x01, SNFC_N74, 0x20},
  {0x74, 0x00, 0x00, 0x02, SNFC_N74, 0x20},
};

uint8_t _n8_bl_ver_list[][6] = {
    {0x00, 0x00, 0x00, 0x00, SNFC_UNKNOWN, 0x00},
    {0x80, 0x00, 0x00, 0x00, SNFC_N8, 0x00},
    {0x81, 0x00, 0x00, 0x00, SNFC_N81, 0x00},
    {0x82, 0x00, 0x00, 0x00, SNFC_N82, 0x00},
    {0x84, 0x00, 0x00, 0x00, SNFC_N84, 0x00},
    {0x84, 0x00, 0x00, 0x01, SNFC_SEN4, 0x00},
    {0x85, 0x00, 0x00, 0x00, SNFC_RN4V, 0x00},
    {0x86, 0x00, 0x00, 0x00, SNFC_SN4V, 0x00}
};

uint8_t _n9_bl_ver_list[][6] = {
    {0x00, 0x00, 0x00, 0x00, SNFC_UNKNOWN, 0x00},
    {0x90, 0x00, 0x00, 0x00, SNFC_SEN6, 0x00},
    {0x90, 0x00, 0x00, 0x01, SNFC_SEN6, 0x00},
    {0x90, 0x00, 0x00, 0x02, SNFC_SEN6, 0x00},
    {0x91, 0x00, 0x00, 0x01, SNFC_SEN6_91, 0x00},
    {0x91, 0x00, 0x00, 0x02, SNFC_SEN6_91, 0x00},
    {0x91, 0x00, 0x00, 0x03, SNFC_SEN6_91, 0x00},
    {0x91, 0x00, 0x00, 0x04, SNFC_SEN6_91, 0x00},
    {0x91, 0x00, 0x00, 0x05, SNFC_SEN6_91, 0x00},
    {0x91, 0x00, 0x00, 0x06, SNFC_SEN6_91, 0x00},
    {0x92, 0x00, 0x00, 0x00, SNFC_SN6VP, 0x00},
    {0x92, 0x00, 0x00, 0x01, SNFC_SN6VP, 0x00},
    {0x92, 0x00, 0x00, 0x02, SNFC_SN6VP, 0x00},
    {0x92, 0x00, 0x00, 0x03, SNFC_SN6VP, 0x00},
    {0x92, 0x00, 0x00, 0x04, SNFC_SN6VP, 0x00},
    {0x92, 0x00, 0x00, 0x05, SNFC_SN6VP, 0x00},
    {0x92, 0x00, 0x00, 0x06, SNFC_SN6VP, 0x00},
    {0x93, 0x00, 0x00, 0x00, SNFC_SN6H, 0x00},
    {0x93, 0x00, 0x00, 0x01, SNFC_SN6H, 0x00},
    {0x93, 0x00, 0x00, 0x02, SNFC_SN6H, 0x00},
    {0x93, 0x00, 0x00, 0x03, SNFC_SN6H, 0x00},
    {0x93, 0x00, 0x00, 0x04, SNFC_SN6H, 0x00},
    {0x93, 0x00, 0x00, 0x05, SNFC_SN6H, 0x00},
    {0x93, 0x00, 0x00, 0x06, SNFC_SN6H, 0x00},
    {0x94, 0x00, 0x00, 0x00, SNFC_RN6H, 0x00},
    {0x94, 0x00, 0x00, 0x01, SNFC_RN6H, 0x00},
    {0x94, 0x00, 0x00, 0x02, SNFC_RN6H, 0x00},
    {0x94, 0x00, 0x00, 0x03, SNFC_RN6H, 0x00},
    {0x94, 0x00, 0x00, 0x04, SNFC_RN6H, 0x00},
    {0x94, 0x00, 0x00, 0x05, SNFC_RN6H, 0x00},
    {0x94, 0x00, 0x00, 0x06, SNFC_RN6H, 0x00}
};

uint8_t productGroup(uint8_t product){
  return product & 0xF0;
}
eNFC_SNFC_PRODUCTS product_map(uint8_t *ver, uint16_t *base_address) {
  size_t i;
  for (i = 0; i < sizeof(_n3_bl_ver_list) / 6; i++) {
    if (ver[0] == _n3_bl_ver_list[i][0] && ver[1] == _n3_bl_ver_list[i][1] &&
        ver[2] == _n3_bl_ver_list[i][2] && ver[3] == _n3_bl_ver_list[i][3]) {
      *base_address = _n3_bl_ver_list[i][5] * 0x100;
              return (eNFC_SNFC_PRODUCTS)_n3_bl_ver_list[i][4];
    }
  }

  for (i = 0; i < sizeof(_n5_bl_ver_list) / 6; i++) {
    if (ver[0] == _n5_bl_ver_list[i][0] && ver[1] == _n5_bl_ver_list[i][1]
        //&& ver[2] == _n5_bl_ver_list[i][2]  // Customer key
        && ver[3] == _n5_bl_ver_list[i][3]) {
      *base_address = _n5_bl_ver_list[i][5] * 0x100;
            return  (eNFC_SNFC_PRODUCTS) _n5_bl_ver_list[i][4];
    }
  }

  for (i = 0; i < sizeof(_n7_bl_ver_list) / 6; i++) {
    if (ver[0] == _n7_bl_ver_list[i][0] && ver[1] == _n7_bl_ver_list[i][1]
        //&& ver[2] == _n7_bl_ver_list[i][2]  // Customer key
        && ver[3] == _n7_bl_ver_list[i][3]) {
      *base_address = _n7_bl_ver_list[i][5] * 0x100;
            return (eNFC_SNFC_PRODUCTS) _n7_bl_ver_list[i][4];
    }
  }

  for (i = 0; i < sizeof(_n8_bl_ver_list) / 6; i++) {
    if (ver[0] == _n8_bl_ver_list[i][0] && ver[1] == _n8_bl_ver_list[i][1]
        //&& ver[2] == _n7_bl_ver_list[i][2]  // Customer key
        && ver[3] == _n8_bl_ver_list[i][3]) {
      *base_address = _n8_bl_ver_list[i][5] * 0x100;
            return (eNFC_SNFC_PRODUCTS) _n8_bl_ver_list[i][4];
    }
  }

//#ifdef CONFIG_COLDRESET
  for (i = sizeof(_n8_bl_ver_list) / 6 -1 ; i  > 0 ;  i--) { // 84 bootloader support (check from latest)
    if (ver[0] == _n8_bl_ver_list[i][0] && ver[1] == _n8_bl_ver_list[i][1]
    && ver[3] >= _n8_bl_ver_list[i][3]) {
         *base_address = _n8_bl_ver_list[i][5] * 0x100;
         return (eNFC_SNFC_PRODUCTS) _n8_bl_ver_list[i][4];
    }
  }
//#endif

  for (i = 0; i < sizeof(_n9_bl_ver_list) / 6; i++) {
    if (ver[0] == _n9_bl_ver_list[i][0]
        && ver[1] == _n9_bl_ver_list[i][1]
        //&& ver[2] == _n9_bl_ver_list[i][2]  // Customer key
        && ver[3] == _n9_bl_ver_list[i][3]) {
        return (eNFC_SNFC_PRODUCTS) _n9_bl_ver_list[i][4];
    }
  }

  return SNFC_UNKNOWN;
}

const char *get_product_name(uint8_t product) {
  size_t i;

  if (product < SNFC_N74) {
    for (i = 0; i < sizeof(_product_info) / sizeof(struct _sproduct_info); i++) {
      if (_product_info[i].group == productGroup(product))
        return _product_info[i].chip_name;
    }
  } else {
    for (i = 0; i < sizeof(_product_info) / sizeof(struct _sproduct_info); i++) {
      if (_product_info[i].group == product)
        return _product_info[i].chip_name;
    }
  }
  return "Unknown product";
}

uint8_t get_product_support_fw(uint8_t product) {
  size_t i;

  if (product < SNFC_N74) {
    for (i = 0; i < sizeof(_product_info) / sizeof(struct _sproduct_info); i++) {
      if (_product_info[i].group == productGroup(product))
        return _product_info[i].major_version;
    }
  } else {
    for (i = 0; i < sizeof(_product_info) / sizeof(struct _sproduct_info); i++) {
      if (_product_info[i].group == product)
        return _product_info[i].major_version;
    }
  }

  return SNFC_UNKNOWN;
}
