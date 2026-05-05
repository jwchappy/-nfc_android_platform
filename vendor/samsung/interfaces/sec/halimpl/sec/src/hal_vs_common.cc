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

#include <hardware/nfc.h>
#if 0
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#endif
#include "hal.h"
#include "hal_msg.h"
#include "osi.h"
#include "util.h"

int hal_vs_send(uint8_t *data, size_t size) {
  int ret;

  ret = __send_to_device(data, size);
  if (ret != (int)size) OSI_loge("VS message send failed");

  return ret;
}

int hal_vs_nci_send(uint8_t oid, uint8_t *data, size_t size) {
  tNFC_NCI_PKT nci_pkt;
  nci_pkt.oct0 = NCI_MT_CMD | NCI_PBF_LAST | NCI_GID_PROP;
  nci_pkt.oid = oid;
  nci_pkt.len = size;

  if (data) memcpy(nci_pkt.payload, data, size);

  return hal_nci_send(&nci_pkt);
}
