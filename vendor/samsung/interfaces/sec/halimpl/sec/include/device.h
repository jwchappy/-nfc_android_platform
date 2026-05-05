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

#include "hal.h"
#include "osi.h"

int device_init(bool data_trace);
void device_deinit(void);
int device_open();
void device_close(void);
int device_set_mode(eNFC_DEV_MODE mode);
int device_sleep(void);
int device_wakeup(void);
int device_write(uint8_t *data, size_t len);
int device_read(uint8_t *buffer, size_t len);
// [START] NPT
int npt_device_open(void);
int device_npt_control(uint16_t npt_type);
int npt_device_set_mode(uint16_t on_off);
// [END] NPT
int sec_kernel_debug(void); // [H17081401]
void data_trace(const char *head, int len, uint8_t *p_data);
bool check_valid_pw_driver();
#ifdef CONFIG_COLDRESET
int device_coldreset(int arg);
#endif
