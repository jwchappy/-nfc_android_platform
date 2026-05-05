#define LOG_TAG "secnfc@1.2-service"
#include <log/log.h>

#include <hidl/LegacySupport.h>
#include "HalSecNfc.h"
#include "SehNfc.h"
#include "Nfc.h"
#include <android/hardware/nfc/1.2/INfc.h>
#include <vendor/samsung/hardware/nfc/2.0/ISehNfc.h>
// Generated HIDL files

using android::hardware::nfc::V1_2::INfc;
using android::hardware::nfc::V1_2::implementation::Nfc;

using vendor::samsung::hardware::nfc::V2_0::ISehNfc;
using vendor::samsung::hardware::nfc::V2_0::implementation::SehNfc;

using android::hardware::configureRpcThreadpool;
using android::hardware::joinRpcThreadpool;
using android::sp;
using android::status_t;
using android::OK;

int main() {

    ALOGD("SEC NFC HAL Service 1.2 is starting.");
    sp<INfc> nfc_service = new Nfc();

    configureRpcThreadpool(1, true /*callerWillJoin*/);
    status_t status = nfc_service->registerAsService();
    if (status != OK) {
        LOG_ALWAYS_FATAL("Could not register service for NFC HAL Iface (%d).", status);
        return -1;
    }
    sp<ISehNfc> sec_nfc_service = new SehNfc();
    status = sec_nfc_service->registerAsService();
    if (status != OK) {
        ALOGD("Could not register service for SEC NFC Extn Iface (%d).", status);
    }
/*
*/
    ALOGD("NFC service is ready");
    joinRpcThreadpool();
    return 1;

}

