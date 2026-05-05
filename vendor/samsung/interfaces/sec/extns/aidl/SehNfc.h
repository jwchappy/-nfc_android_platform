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

#pragma once

#ifndef VENDOR_SAMSUNG_NFC_AIDL_SECNFC_H
#define VENDOR_SAMSUNG_NFC_AIDL_SECNFC_H

#include <aidl/vendor/samsung/hardware/nfc_aidl/BnSehNfc.h>
#include <aidl/android/hardware/nfc/NfcStatus.h>
#include <android-base/logging.h>

namespace aidl {
namespace vendor {
namespace samsung {
namespace hardware {
namespace nfc_aidl {

using ::aidl::vendor::samsung::hardware::nfc_aidl::ISehNfc;

class SehNfc : public BnSehNfc {
    // Methods from ::vendor::samsung::hardware::nfc::V2_0::ISehNfc follow.
    ::ndk::ScopedAStatus sehGetProperty(const std::string& key,
                                        std::string* _aidl_return) ;

    ::ndk::ScopedAStatus sehIsDriverPinStatusPrintable(bool* _aidl_return) ;

    ::ndk::ScopedAStatus sehIsNptModeSupported(bool* _aidl_return) ;

    ::ndk::ScopedAStatus sehLoadPersistLog(int8_t index,
                                            std::string* _aidl_return) ;

    ::ndk::ScopedAStatus sehPrintDriverPinStatus(bool* _aidl_return) ;

    ::ndk::ScopedAStatus sehResetEse(bool* _aidl_return) ;

    ::ndk::ScopedAStatus sehSavePersistLog(int8_t reason,
                                           int8_t* _aidl_return) ;

    ::ndk::ScopedAStatus sehSetNptModeEnabled(bool enabled,
                                              bool* _aidl_return) ;

    ::ndk::ScopedAStatus sehSetProperty(const std::string& key,
                                        const std::string& value,
                                        bool* _aidl_return) ;
};

}  // namespace nfc_aidl
}  // namespace hardware
}  // namespace samsung
}  // namespace vendor
}  // namespace aidl

#endif  // VENDOR_SAMSUNG_NFC_AIDL_SECNFC_H
