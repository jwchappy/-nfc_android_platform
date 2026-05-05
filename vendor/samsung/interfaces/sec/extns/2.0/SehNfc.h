#ifndef VENDOR_SAMSUNG_NFC_V2_0_SECNFC_H
#define VENDOR_SAMSUNG_NFC_V2_0_SECNFC_H

#include <hidl/MQDescriptor.h>
#include <hidl/Status.h>
#include <log/log.h>


#include "vendor/samsung/hardware/nfc/2.0/ISehNfc.h"
namespace vendor {
namespace samsung {
namespace hardware {
namespace nfc {
namespace V2_0 {
namespace implementation {

using ::android::hidl::base::V1_0::IBase;
using ::vendor::samsung::hardware::nfc::V2_0::ISehNfc;
using ::android::hardware::hidl_array;
using ::android::hardware::hidl_memory;
using ::android::hardware::hidl_string;
using ::android::hardware::hidl_vec;
using ::android::hardware::Return;
using ::android::hardware::Void;
using ::android::sp;
using ::android::wp;


struct SehNfc : public ISehNfc {
    // Methods from ::vendor::samsung::hardware::nfc::V2_0::ISehNfc follow.
    Return<void> sehGetProperty(const hidl_string& key, sehGetProperty_cb _hidl_cb) ;
    Return<bool> sehSetProperty(const hidl_string& key, const hidl_string& value) ;
    Return<bool> sehIsNptModeSupported() ;
    Return<bool> sehSetNptModeEnabled(bool enabled) ;
    Return<bool> sehIsDriverPinStatusPrintable() ;
    Return<bool> sehPrintDriverPinStatus() ;
    Return<uint8_t> sehSavePersistLog(uint8_t reason) ;
    Return<void> sehLoadPersistLog(uint8_t index, sehLoadPersistLog_cb _hidl_cb) ;
    Return<bool> sehResetEse() ;


};

// FIXME: most likely delete, this is only for passthrough implementations
// extern "C" ISehNfc* HIDL_FETCH_ISehNfc(const char* name);

}  // namespace implementation
}  // namespace V2_0
}  // namespace nfc
}  // namespace hardware
}  // namespace samsung
}  // namespace vendor

#endif  // VENDOR_SAMSUNG_NFC_V2_0_SECNFC_H
