/******************************************************************************
 *
 *  Copyright 2019 Samsung
 *
 *  Licensed under the Apache License, Version 2.0 (the "License");
 *  you may not use this file except in compliance with the License.
 *  You may obtain a copy of the License at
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

#include "SehNfc.h"
#include <log/log.h>
#include "HalSecNfc_extns.h"
#include "vendor/samsung/hardware/nfc/2.0/ISehNfc.h"

using vendor::samsung::hardware::nfc::V2_0::ISehNfc;

namespace vendor {
namespace samsung {
namespace hardware {
namespace nfc {
namespace V2_0 {
namespace implementation {

// Methods from ::vendor::samsung::hardware::nfc::V2_0::ISehNfc follow.
Return<void> SehNfc::sehGetProperty(const hidl_string& key, sehGetProperty_cb _hidl_cb) {
  std::string result = nfc_hal_prop_get((char const *)key.c_str());
  _hidl_cb(result);
  return Void();

}

Return<bool> SehNfc::sehSetProperty(const hidl_string& key, const hidl_string& value) {
  //nfc_hal_prop_set(key.c_str(),value.c_str());
  if(nfc_hal_is_setable_property(key.c_str(), value.c_str())){
    nfc_hal_set_property_info(key.c_str(),value.c_str());
    return true;
  }
  else
    return false;
}

Return<bool> SehNfc::sehIsNptModeSupported() {
    return nfc_hal_is_npt_support();
}

Return<bool> SehNfc::sehSetNptModeEnabled(bool enabled) {
  bool ret = false;
  if(nfc_hal_is_npt_support()){
    if(enabled == true)
      ret = nfc_hal_npt_control_enable();
    else if(enabled == false)
      ret = nfc_hal_npt_control_disable();
  }
  return ret;
}

Return<bool> SehNfc::sehIsDriverPinStatusPrintable() {
  bool ret = nfc_hal_is_kernel_printible();
  return ret;
}

Return<bool> SehNfc::sehPrintDriverPinStatus() {
  bool ret = nfc_hal_is_kernel_printible();
  if(ret)
    nfc_hal_kernel_debug();

  return ret;
}

Return<uint8_t> SehNfc::sehSavePersistLog(uint8_t reason) {
  return nfc_hal_nci_log_dump(reason);
}

Return<void> SehNfc::sehLoadPersistLog(uint8_t index, sehLoadPersistLog_cb _hidl_cb) {
  std::string result = nfc_hal_get_persist_nci_log(index);
  _hidl_cb(result);

  return Void();
}

Return<bool> SehNfc::sehResetEse() {
    bool ret = resetESE();
    return ret;
}


// Methods from ::android::hidl::base::V1_0::IBase follow.
}  // namespace implementation
}  // namespace V2_0
}  // namespace nfc
}  // namespace hardware
}  // namespace samsung
}  // namespace vendor
