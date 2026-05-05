/******************************************************************************
 *
 *  Copyright (C) 1999-2014 Broadcom Corporation
 *
 *  Licensed under the Apache License, Version 2.0 (the "License");
 *  you may not use this file except in compliance with the License.
 *  You may obtain a copy of the License at:
 *
 *  http://www.apache.org/licenses/LICENSE-2.0
 *
 *  Unless required by applicable law or agreed to in writing, software
 *  distributed under the License is distributed on an "AS IS" BASIS,
 *  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *  See the License for the specific language governing permissions and
 *  limitations under the License.
 *
 ******************************************************************************/

/******************************************************************************
 *
 *  This file contains the definition from NCI specification
 *
 ******************************************************************************/

#ifndef SEC_NFC_NCI_DEFS_H
#define SEC_NFC_NCI_DEFS_H

#define NFC_PROPERTY_FW_VERSION                   "nfc.fw.ver"
#define NFC_PROPERTY_RF_REG_DISPLAY_VERSION       "nfc.fw.rfreg_display_ver"

#define NCI_SLSI_RSP_TIMEOUT                      3000
#define NCI_SLSI_FWUP_TIMEOUT                     13000

#define SMX_NFCEE_ID_DH           0x00
#define SMX_NFCEE_ID_ESE          0x01
#define SMX_NFCEE_ID_SIM          0x02
#define SMX_NFCEE_ID_ESIM1        0x05

#define LSI_NFCEE_ID_DH           0x00
#define LSI_NFCEE_ID_ESE          0x82
#define LSI_NFCEE_ID_SIM          0x83
#define LSI_NFCEE_ID_ESIM         0x84

#define LSI_T4T_NFCEE_ID          0x15

#define NCI_SMX_PROP_ANDROID                      0x3E

/* Samsung Proprietary Opcodes */
#define NCI_SMX_GET_NCI_VERSION_OID               0x00
#define NCI_SMX_COVER_START_AUTH_OID              0x10
#define NCI_SMX_COVER_TRANS_AUTH_OID              0x11
#define NCI_SMX_COVER_STOP_AUTH_OID               0x12
#define NCI_SMX_COVER_ERROR_NTF_OID               0x13
#define NCI_SMX_GET_SWP_STATE_OID                 0x20
#define NCI_SMX_PRBS_OID                          0x21
#define NCI_SMX_GET_RESO_FREQ_OID                 0x22
#define NCI_SMX_SELECT_PREFER_PORT_OID            0x23
#define NCI_SMX_SE_READER_MODE_NTF_OID            0x5E
#define NCI_SMX_FW_DONWLOAD_STATUS_NTF_OID        0x60
#define NCI_SMX_APPLY_RF_FOR_COVER_OID            0x70
#define NCI_SMX_APPLY_RF_FOR_SPECIAL_OID          0x71
#define NCI_SMX_RESET_SE_OID                      0x80
#define NCI_SMX_NFCEE_ACTION_EXTRA_NTF_OID        0x90
#define NCI_SMX_NFCEE_ERROR_NTF_OID               0x91
#define NCI_SMX_NFCC_ERROR_NTF_OID                0x92
#define NCI_SMX_T4T_CONCTACTLESS_READ_OID         0xF1

/* Samsung Proprietary Error Code */
#define SMX_SWP_TIMEOUT_ERR                       0x01
#define SMX_SWP_BUSY_ERR                          0x02
#define SMX_SWP_ACTIVATION_ERR                    0x03
#define SMX_REPEAT_REJ_ERR                        0x04

/* SLSI Proprietary Opcodes */
#define NCI_SLSI_COVER_START_AUTH_OID             0x3C
#define NCI_SLSI_COVER_TRANS_AUTH_OID             0x3B
#define NCI_SLSI_COVER_STOP_AUTH_OID              0x3D
#define NCI_SLSI_COVER_ERROR_NTF_OID              0x1B
#define NCI_SLSI_SET_SIMVDD2_OID                  0x30
#define NCI_SLSI_GET_SWP_STATE_OID                0x31
#define NCI_SLSI_PRBS_OID                         0x32
#define NCI_SLSI_GET_RESO_FREQ_OID                0x37
#define NCI_SLSI_SE_READER_MODE_NTF_OID           0x33
#define NCI_SLSI_APPLY_RF_FOR_COVER_OID           0x1E
#define NCI_SLSI_DTA_VERSION_OID                  0x3E
#define NCI_SLSI_NFCEE_ERROR_NTF_OID              0x3F
#define NCI_SLSI_NFCC_ERROR_NTF_OID               0x3F
#define NCI_SLSI_FW_DONWLOAD_STATUS_NTF_OID       0xFF

#define NCI_SLSI_SET_T4T_AID                      0x0D

#define NCI_SLSI_DTA_DIGITAL_MODE                 0x01
#define NCI_SLSI_DTA_ANALOG_MODE                  0x02

/* DBG_BIGDATA_ERROR_CODE */
#define     SLSI_SIM_TIMEOUT_ERR                  0x04
#define     SLSI_SIM_RESET_ERR                    0x05
#define     SLSI_SIM_BUSY_ERR                     0x06
#define     SLSI_SIM_STUCK_ERR                    0x0D

#define     SLSI_ESE_STUCK_ERR                    0x0B
#define     SLSI_ESE_RECOVER_ERR                  0x0C
#define     SLSI_ESE_COLD1_ERR                    0x15
#define     SLSI_ESE_COLD2_ERR                    0x16

#define     SLSI_NFCC_I2C_FAIL_ERR                0x17
#define     SLSI_NFCC_I2C_RX1_ERR                 0x18
#define     SLSI_NFCC_I2C_RX2_ERR                 0x19
#define     SLSI_NFCC_I2C_RX3_ERR                 0x28
#define     SLSI_NFCC_I2C_RX4_ERR                 0x29
#define     SLSI_NFCC_EXT_CLK1_ERR                0x80
#define     SLSI_NFCC_EXT_CLK2_ERR                0x81
#define     SLSI_NFCC_EXT_CLK3_ERR                0x82
#define     SLSI_NFCC_EXT_CLK4_ERR                0x83

/* NCI Forum Command/Response */
#define NCI_CORE_CMD                              0x20
#define NCI_RF_CMD                                0x21
#define NCI_NFCEE_CMD                             0x22
#define NCI_PROP_CMD                              0x2F

#define NCI_CORE_RSP                              0x40
#define NCI_RF_RPS                                0x41
#define NCI_NFCEE_RSP                             0x42
#define NCI_PROP_RSP                              0x4F

#define NCI_CORE_NTF                              0x60
#define NCI_RF_NTF                                0x61
#define NCI_NFCEE_NTF                             0x62
#define NCI_PROP_NTF                              0x6F

/* NCI Forum Opcodes */
#define NCI_CORE_RESET_OID                        0x00
#define NCI_NFCEE_ACTION_OID                      0x09

#endif /* SEC_NFC_NCI_DEFS_H */
