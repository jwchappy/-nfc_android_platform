/******************************************************************************
 *
 *  Copyright 2023 Samsung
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

typedef uint16_t NFCSTATUS; /* Return values */
#define NFCSTATUS_SUCCESS (0x0000)
#define NFCSTATUS_FAILED (0x00FF)

using ::aidl::vendor::samsung::hardware::nfc_aidl::ISehNfc;

namespace aidl {
namespace vendor {
namespace samsung {
namespace hardware {
namespace nfc_aidl {

::ndk::ScopedAStatus SehNfc::sehGetProperty(const std::string& key,
                                        std::string* _aidl_return)
{
  *_aidl_return = nfc_hal_prop_get((char const *)key.c_str());
  return ndk::ScopedAStatus::ok();
}

::ndk::ScopedAStatus SehNfc::sehIsDriverPinStatusPrintable(bool* _aidl_return)
{
  *_aidl_return = nfc_hal_is_kernel_printible();
  return *_aidl_return == true ? ndk::ScopedAStatus::ok()
                               : ndk::ScopedAStatus::fromServiceSpecificError(-1);
}

::ndk::ScopedAStatus SehNfc::sehIsNptModeSupported(bool* _aidl_return)
{
  *_aidl_return = nfc_hal_is_npt_support();

  return *_aidl_return == true ? ndk::ScopedAStatus::ok()
                               : ndk::ScopedAStatus::fromServiceSpecificError(-1);
}

::ndk::ScopedAStatus SehNfc::sehLoadPersistLog(int8_t index,
                                            std::string* _aidl_return)
{
  *_aidl_return = nfc_hal_get_persist_nci_log(index);
  return ndk::ScopedAStatus::ok();
}

::ndk::ScopedAStatus SehNfc::sehPrintDriverPinStatus(bool* _aidl_return)
{
  *_aidl_return = nfc_hal_is_kernel_printible();
  if(*_aidl_return)
    nfc_hal_kernel_debug();

  return *_aidl_return == true ? ndk::ScopedAStatus::ok()
                               : ndk::ScopedAStatus::fromServiceSpecificError(-1);
}

::ndk::ScopedAStatus SehNfc::sehResetEse(bool* _aidl_return)
{
  *_aidl_return = resetESE();
  return *_aidl_return == true ? ndk::ScopedAStatus::ok()
                               : ndk::ScopedAStatus::fromServiceSpecificError(-1);
}

::ndk::ScopedAStatus SehNfc::sehSavePersistLog(int8_t reason,
                                            int8_t* _aidl_return)
{
  *_aidl_return = nfc_hal_nci_log_dump(reason);
  return ndk::ScopedAStatus::ok();
}

::ndk::ScopedAStatus SehNfc::sehSetNptModeEnabled(bool enabled,
                                              bool* _aidl_return)
{
  if(nfc_hal_is_npt_support()){
    if(enabled == true)
      *_aidl_return = nfc_hal_npt_control_enable();
    else if(enabled == false)
      *_aidl_return = nfc_hal_npt_control_disable();
  }

  return *_aidl_return == true ? ndk::ScopedAStatus::ok()
                               : ndk::ScopedAStatus::fromServiceSpecificError(-1);
}


::ndk::ScopedAStatus SehNfc::sehSetProperty(const std::string& key,
                                        const std::string& value,
                                        bool* _aidl_return)
{
  NFCSTATUS status = NFCSTATUS_FAILED;
  if(nfc_hal_is_setable_property(key.c_str(), value.c_str())){
    nfc_hal_set_property_info(key.c_str(),value.c_str());
    *_aidl_return = true;
    status = NFCSTATUS_SUCCESS;
  }
  else
    *_aidl_return = false;

  return status == NFCSTATUS_SUCCESS
             ? ndk::ScopedAStatus::ok()
             : ndk::ScopedAStatus::fromServiceSpecificError(-1);
}

}  // namespace nfc_aidl
}  // namespace hardware
}  // namespace samsung
}  // namespace vendor
}  // namespace aidl
