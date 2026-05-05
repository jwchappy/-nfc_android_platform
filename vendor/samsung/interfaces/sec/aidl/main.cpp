/*
 * Copyright (C) 2021 The Android Open Source Project
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include <android-base/logging.h>
#include <android-base/properties.h>
#include <android/binder_manager.h>
#include <android/binder_process.h>
#include <dlfcn.h>

#include <thread>

#include "SehNfc.h"
#include "Nfc.h"

using namespace std;
using ::aidl::android::hardware::nfc::Nfc;
using ::aidl::vendor::samsung::hardware::nfc_aidl::ISehNfc;
using ::aidl::vendor::samsung::hardware::nfc_aidl::SehNfc;

void startSecNfcAidlService() {
  ALOGI("SEC NFC Extn Service is starting.");
  std::shared_ptr<SehNfc> sec_nfc_service = ndk::SharedRefBase::make<SehNfc>();
  const std::string secNfcInstName =
      std::string() + SehNfc::descriptor + "/default";
  ALOGI("SecNfc Registering service: %s", secNfcInstName.c_str());
  binder_status_t status = AServiceManager_addService(
      sec_nfc_service->asBinder().get(), secNfcInstName.c_str());
  ALOGI("SecNfc Registered ISecNfc service status: %d", status);
  if(status != STATUS_OK)
    ALOGE("Please check sepolicy for NFC HAL ..!!!");

  CHECK(status == STATUS_OK);
  ABinderProcess_joinThreadPool();
}

int main() {
    ALOGD("SEC NFC AIDL HAL Service is starting up.");

    if (!ABinderProcess_setThreadPoolMaxThreadCount(1)) {
      LOG(INFO) << "failed to set thread pool max thread count";
      return 1;
    }
    std::shared_ptr<Nfc> nfc_service = ndk::SharedRefBase::make<Nfc>();

    const std::string nfcInstName = std::string() + Nfc::descriptor + "/default";
    binder_status_t status = AServiceManager_addService(
        nfc_service->asBinder().get(), nfcInstName.c_str());
    CHECK(status == STATUS_OK);

    thread t1(startSecNfcAidlService);
    ABinderProcess_joinThreadPool();
    return 0;
}

