#ifndef __NFC_SEC_HAL2__
#define __NFC_SEC_HAL2__
#include <hardware/nfc.h>
#include "Nfc.h"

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
void nfc_hal_getVendorConfig(android::hardware::nfc::V1_1::NfcConfig& config);
//HIDL INFc 1.2
void nfc_hal_getVendorConfig_1_2(android::hardware::nfc::V1_2::NfcConfig& config);

#endif  // __NFC_SEC_HAL2__
