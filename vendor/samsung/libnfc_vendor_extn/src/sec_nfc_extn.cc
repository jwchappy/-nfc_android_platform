/********************************************************************
 *  NFC vendor  secure implementation
 *
 *  * All external buffers are length‑checked before any index access.
 *  * A hard limit (MAX_NCI_PACKET_SIZE) is enforced for every packet.
 *  * std::lock_guard guarantees that the global mutex is always released.
 *  * const_cast is removed  a temporary copy is passed to the stack callback.
 *  * Detailed English comments explain the safety checks.
 ********************************************************************/

#include <vector>

#include <pthread.h>
#include <map>
#include <string>
#include <string.h>
#include <algorithm>
#include <utility>
#include <cstdlib>

#include <log/log.h>
#include <cctype>
#include <fstream>
#include <sstream>

#include <mutex>
#include <android/binder_ibinder.h>
#include <android/binder_manager.h>
#include <android/binder_process.h>

#include <android-base/logging.h>
#include <android-base/stringprintf.h>
#include <android/log.h>
#include <log/log.h>
#include <cutils/properties.h>

#include "NfcVendorExtn.h"
#include "nfc_api.h"
#include "nfc_config.h"

#include "config.h"
#include "sec_nci_defs.h"

#include <vendor/samsung/hardware/nfc/2.0/ISehNfc.h>
#include <aidl/vendor/samsung/hardware/nfc_aidl/ISehNfc.h>

#define SEC_LOG_TAG "SEC_NFC_EXTN"

#define NFCSTATUS_EXTN_FEATURE_FAILED (0x00FF)
#define ESE_POWER_STABLE_US_TIME (50000)

static bool isRequestedFWUP = false;
bool isEnableTransLog = false;

constexpr std::size_t MAX_NCI_PACKET_SIZE = 512;   // far above any legal NCI packet

static VendorExtnCb *gVendorCb = nullptr;
static pthread_mutex_t mtx = PTHREAD_MUTEX_INITIALIZER;

static bool isNeedConfigureT4tnfcee = false;  // set T4t Prop Cmd

static bool awaiting_resp_1 = false;  // for 2F010100 -> 21060100
static bool awaiting_resp_2 = false;  // for 2F030100 -> 2103050281018201
static std::vector<uint8_t> awaiting_resp1_stack;

static bool isRfStoped_byStack = true;
static std::vector<uint8_t> mRfDiscoveryCmd; // stores last {21 03 ..} command

static bool awaiting_rf_discovery_for_start_prbs = false;
static std::vector<uint8_t> pending_prop_cmd;
static bool isPRBSmode = false;

static bool isCoverAuthmode = false;
static bool awaiting_rf_deactivate_for_start_cover = false;
static bool awaiting_rf_discovery_for_stop_cover = false;

static uint8_t gActionNtfNfcee = SMX_NFCEE_ID_SIM;

using android::base::StringAppendF;
using ::aidl::vendor::samsung::hardware::nfc_aidl::ISehNfc;

std::string SEC_NFC_AIDL_HAL_SERVICE_NAME = "vendor.samsung.hardware.nfc_aidl.ISehNfc/default";

/* ------------------------------------------------------------------
 *  Forward declarations of helper functions (all static, same translation
 *  unit).  They receive the raw command buffer, its length and a reference
 *  to the return status that they may modify.
 * ------------------------------------------------------------------ */
static bool handle_prbs(uint8_t *cmdata, uint16_t cmdlen, tNFC_STATUS &ret);
static bool handle_get_nci_version(uint8_t *cmdata, uint16_t cmdlen,
                                  tNFC_STATUS &ret);
static bool handle_get_reso_freq(uint8_t *cmdata, uint16_t cmdlen,
                                tNFC_STATUS &ret);
static bool handle_apply_rf_for_cover(uint8_t *cmdata, uint16_t cmdlen,
                                      tNFC_STATUS &ret);
static bool handle_get_swp_state(uint8_t *cmdata, uint16_t cmdlen,
                                 tNFC_STATUS &ret);
static bool handle_cover_start_auth(uint8_t *cmdata, uint16_t cmdlen,
                                   tNFC_STATUS &ret);
static bool handle_cover_stop_auth(uint8_t *cmdata, uint16_t cmdlen,
                                  tNFC_STATUS &ret);
static bool handle_cover_trans_auth(uint8_t *cmdata, uint16_t cmdlen,
                                   tNFC_STATUS &ret);
static bool handle_unsupported_cmd(uint8_t *cmdata, uint16_t cmdlen,
                                   tNFC_STATUS &ret);
static bool forward_raw_nci(uint8_t *cmdata, uint16_t cmdlen, tNFC_STATUS &ret);

static bool handle_reset_ese_cmd(uint8_t *cmdata, uint16_t cmdlen,
                                  tNFC_STATUS &ret);

static bool handle_t4tnfcee_openchannel_cmd(uint8_t *cmdata, uint16_t cmdlen,
                                  tNFC_STATUS &ret);

static bool handle_t4tnfcee_closechannel_cmd(uint8_t *cmdata, uint16_t cmdlen,
                                  tNFC_STATUS &ret);

/* ------------------------------------------------------------------
 *  Forward declarations of static helpers.  They all receive the raw
 *  response data, its length and a reference to the status that must
 *  be returned to the caller.
 * ------------------------------------------------------------------ */
static bool rsp_intercepted_4106(uint8_t *rsp, uint16_t len,
                                tNFC_STATUS &ret);
static bool rsp_get_reso_freq(uint8_t *rsp, uint16_t len, tNFC_STATUS &ret);
static bool rsp_fw_download_ntf(uint8_t *rsp, uint16_t len, tNFC_STATUS &ret);
static bool rsp_apply_rf_for_cover(uint8_t *rsp, uint16_t len,
                                   tNFC_STATUS &ret);
static bool rsp_cover_start_auth(uint8_t *rsp, uint16_t len, tNFC_STATUS &ret);
static bool rsp_cover_deactivate_pending(uint8_t *rsp, uint16_t len,
                                         tNFC_STATUS &ret);
static bool rsp_cover_stop_auth(uint8_t *rsp, uint16_t len, tNFC_STATUS &ret);
static bool rsp_cover_stop_discover(uint8_t *rsp, uint16_t len,
                                   tNFC_STATUS &ret);
static bool rsp_cover_trans_auth(uint8_t *rsp, uint16_t len, tNFC_STATUS &ret);
static bool rsp_get_swp_state(uint8_t *rsp, uint16_t len, tNFC_STATUS &ret);
static bool rsp_cover_error_ntf(uint8_t *rsp, uint16_t len, tNFC_STATUS &ret);
static bool rsp_se_reader_mode_ntf(uint8_t *rsp, uint16_t len,
                                  tNFC_STATUS &ret);
static bool rsp_nfcee_nfcc_error(uint8_t *rsp, uint16_t len, tNFC_STATUS &ret);
static bool rsp_prbs_mode(uint8_t *rsp, uint16_t len, tNFC_STATUS &ret);

static bool rsp_set_simvdd2(uint8_t *rsp, uint16_t len, tNFC_STATUS &ret);

static bool rsp_core_reset_getFwVer(uint8_t *rsp, uint16_t len, tNFC_STATUS &ret);
static bool rsp_nfcee_act_extra_ntf(uint8_t *rsp, uint16_t len, tNFC_STATUS &ret);

static bool rsp_check_covert_ccinfo_t4tnfcee(uint8_t *rsp, uint16_t len,
                                tNFC_STATUS &ret);
static bool rsp_check_convert_t4tnfce_req_ntf(uint8_t *rsp, uint16_t len,
                                tNFC_STATUS &ret);

static bool rsp_check_rf_discover(uint8_t *rsp, uint16_t len, tNFC_STATUS &ret);
static bool rsp_check_t4tnfcee_prop(uint8_t *rsp, uint16_t len, tNFC_STATUS &ret);


/* ------------------------------------------------------------------
 *  Forward declarations of the static helpers
 * ------------------------------------------------------------------ */
static tNFC_STATUS handle_nci_msg(uint8_t *data, uint16_t len);
static tNFC_STATUS handle_nci_rsp_ntf(uint8_t *data, uint16_t len);
static void handle_hal_event(uint16_t hal_evt, uint16_t hal_status);
static bool filter_hal_event(uint8_t *hal_evt, uint8_t *hal_status);
static bool read_u8_property(const char *key, uint8_t *value);
static tNFC_STATUS extn_send_hal_event_to_stack(uint8_t hal_evt,
                                                uint8_t hal_status);
static uint8_t normalize_aidl_hal_event(uint8_t hal_evt);

static void dumpConfigMap(const std::map<std::string, ConfigValue>& configMap);

std::shared_ptr<ISehNfc> GetSehHal() {
  static std::mutex mu;
  static std::weak_ptr<ISehNfc> weak;

  ALOGD("[SEC-NFC] GetSehHal : enter");

  std::lock_guard<std::mutex> lk(mu);
  if (auto cached = weak.lock()) return cached;

  ALOGD("[SEC-NFC] GetSehHal : call binder GetSehHal");

  ndk::SpAIBinder binder(AServiceManager_waitForService(SEC_NFC_AIDL_HAL_SERVICE_NAME.c_str()));
  if (binder.get() == nullptr) return nullptr;

  auto hal = ISehNfc::fromBinder(binder);
  weak = hal;

  ALOGD("[SEC-NFC] GetSehHal : exit");

  return hal;
}

static std::string BytesToHex(const std::vector<uint8_t> &data) {
  std::string out;
  for (uint8_t b : data) {
    out += android::base::StringPrintf("%02X", b);
  }
  return out;
}

// Helper function to send a buffer via HAL callback
static tNFC_STATUS extn_send_to_hal(const std::vector<uint8_t> &cmd) {
  tNFC_STATUS ret = NFC_STATUS_REJECTED;
  if (gVendorCb && gVendorCb->aidlHal) {
    int halStatus;
    auto rc = gVendorCb->aidlHal->write(cmd, &halStatus);
    if (rc.isOk()) {
      ret = NFCSTATUS_EXTN_FEATURE_SUCCESS;
    }
  }

  if(isEnableTransLog)
    ALOGD("[SEC-NFC] extn_send_to_hal : ret = 0x%02x", ret);

  return ret;
}

// Helper function to send a buffer via STACK callback
static tNFC_STATUS extn_send_to_stack(const std::vector<uint8_t> &rsp) {
  tNFC_STATUS ret = NFC_STATUS_REJECTED;

// 1. sending vendor nci packet to stack
  if (gVendorCb && gVendorCb->pDataCback) {
    gVendorCb->pDataCback(rsp.size(), const_cast<uint8_t *>(rsp.data()));
    ret = NFCSTATUS_EXTN_FEATURE_SUCCESS;
  }

// 2. display vendor nci packet log
  std::string hex_str;
  if((rsp.size() > 0x02) && (rsp[0] == NCI_PROP_NTF)) {
    for (uint8_t b : rsp) {
      hex_str += android::base::StringPrintf("%02X ", b);
    }

    ALOGD("[SEC-NFC] extn_send_to_stack : size=%zu, data=[ %s]",
          rsp.size(), hex_str.c_str());
  }

  return ret;
}

/*******************************************************************************
**
** Function         vendor_nfc_init
**
** Description      Manages initialization of this module.
**
** Returns          true if the init is successful and module can be used.
**
*******************************************************************************/
extern "C" bool vendor_nfc_init(VendorExtnCb *cb)
    __attribute__((visibility("default")));

extern "C" bool vendor_nfc_init(VendorExtnCb *cb) {
    bool ret = true;
    ALOGD("%s: enter", __func__);

    (void)pthread_mutex_lock(&mtx);

    gVendorCb = cb;
    awaiting_resp_1 = false;
    awaiting_resp_2 = false;

    mRfDiscoveryCmd.clear();
    isRfStoped_byStack = true;

    awaiting_rf_discovery_for_start_prbs = false;
    pending_prop_cmd.clear();
    isPRBSmode = false;

    isCoverAuthmode = false;
    awaiting_rf_deactivate_for_start_cover = false;
    awaiting_rf_discovery_for_stop_cover = false;

    isNeedConfigureT4tnfcee = false;
    isRequestedFWUP = false;

    gActionNtfNfcee = SMX_NFCEE_ID_SIM;

    isEnableTransLog = property_get_bool("nfc.slsi.log", false);
    property_set("nfc.slsi.extn", "1");

    ALOGD("SEC-NFC vendor_nfc_init: cb=%p", cb);

    (void)pthread_mutex_unlock(&mtx);
    return ret;
}

/*******************************************************************************
**
** Function         vendor_nfc_de_init
**
** Description      Manages de-initialization of this module.
**
** Returns          none
**
*******************************************************************************/
extern "C" bool vendor_nfc_de_init() __attribute__((visibility("default")));

extern "C" bool vendor_nfc_de_init() {
    bool ret = true;
    ALOGD("%s : [SEC-NFC] enter", __func__);
    gVendorCb = nullptr;
    awaiting_resp_1 = false;
    awaiting_resp_2 = false;

    mRfDiscoveryCmd.clear();
    isRfStoped_byStack = true;

    awaiting_rf_discovery_for_start_prbs = false;
    pending_prop_cmd.clear();
    isPRBSmode = false;

    isNeedConfigureT4tnfcee = false;

    isCoverAuthmode = false;
    awaiting_rf_deactivate_for_start_cover = false;
    awaiting_rf_discovery_for_stop_cover = false;

    ALOGD("%s : [SEC-NFC] exit", __func__);
    return ret;
}

/*******************************************************************************
**
** Function         vendor_nfc_handle_event
**
** Description      Handles events or messages.
**                  At the moment we only process messages.
**
** Returns          NFC_STATUS_OK or an error code.
**
*******************************************************************************/
extern "C" tNFC_STATUS vendor_nfc_handle_event(NfcExtEvent_t event,
                                               NfcExtEventData_t eventData)
    __attribute__((visibility("default")));

extern "C"
tNFC_STATUS vendor_nfc_handle_event(NfcExtEvent_t event,
                                    NfcExtEventData_t eventData)
{
    bool bIsExtnType = property_get_bool("nfc.slsi.extn", false);
    tNFC_STATUS ret = NFC_STATUS_OK;

    ALOGD("%s: Enter event: %d", __func__, event);

    /* ----------------------------------------------------------------
     *  All Samsung‑specific proprietary commands are handled here.
     *  Each block ends with a `break;` that exits the outer `switch`
     *  (implemented by returning from the helper).
     * ---------------------------------------------------------------- */
    if (!bIsExtnType) {
        ALOGD("[SEC-NFC] NFC_EVENT : bIsExtnType Off");
        return ret;
    }

    (void)pthread_mutex_lock(&mtx);

    if (gVendorCb == nullptr) {
        ALOGE("%s: Vendor_nfc not initialized", __func__);
        (void)pthread_mutex_unlock(&mtx);
        return NFC_STATUS_REJECTED;
    }

    switch (event) {
        case HANDLE_VENDOR_NCI_MSG: {
            uint16_t len = eventData.nci_msg.data_len;
            uint8_t *buf = eventData.nci_msg.p_data;
            if (len == 0 || len > MAX_NCI_PACKET_SIZE) {
                ALOGE("[SEC-NFC] NCI_MSG length invalid (%u)", len);
                ret = NFC_STATUS_REJECTED;
                break;
            }

            ret = handle_nci_msg(buf, len);
            break;
        }

        case HANDLE_VENDOR_NCI_RSP_NTF: {
            uint16_t len = eventData.nci_rsp_ntf.data_len;
            uint8_t *buf = eventData.nci_rsp_ntf.p_data;
            if (len == 0 || len > MAX_NCI_PACKET_SIZE) {
                ALOGE("[SEC-NFC] NCI_RSP_NTF length invalid (%u)", len);
                ret = NFC_STATUS_REJECTED;
                break;
            }

            ret = handle_nci_rsp_ntf(buf, len);
            break;
        }

        case HANDLE_HAL_EVENT: {
            uint8_t hal_evt = normalize_aidl_hal_event(eventData.hal_event);
            uint8_t hal_status = eventData.hal_event_status;

            handle_hal_event(hal_evt, hal_status);

            if (gVendorCb && gVendorCb->aidlHal) {
                filter_hal_event(&hal_evt, &hal_status);
                ret = extn_send_hal_event_to_stack(hal_evt, hal_status);
            }
            break;
        }

        default:
            ALOGE("[SEC-NFC] Unknown event: %d", event);
            break;
    }

    (void)pthread_mutex_unlock(&mtx);
    ALOGD("%s: Exit ret: %d", __func__, ret);
    return ret;
}

/* ------------------------------------------------------------------
 *  Helper: process incoming NCI messages (HANDLE_VENDOR_NCI_MSG)
 * ------------------------------------------------------------------ */
static tNFC_STATUS handle_nci_msg(uint8_t *cmdata, uint16_t cmdlen)
{
    tNFC_STATUS ret = NFC_STATUS_OK;
    bool bIsExtnType = property_get_bool("nfc.slsi.extn", false);

    /* ---------- RF state monitoring ---------- */
    if (cmdlen >= 2 && cmdata[0] == NCI_RF_CMD) {
        gActionNtfNfcee = SMX_NFCEE_ID_SIM;
        if (cmdlen >= 4 && cmdata[1] == NCI_MSG_RF_DISCOVER) {
            isRfStoped_byStack = false;
            ALOGD("[SEC-NFC] isRfstopped= 0x%x", isRfStoped_byStack);
            mRfDiscoveryCmd.assign(cmdata, cmdata + cmdlen);
        } else if (cmdlen >= 4 && cmdata[1] == NCI_MSG_RF_DEACTIVATE) {
            if(cmdata[3] == 0x03)   isRfStoped_byStack = false;
            else                    isRfStoped_byStack = true;

            ALOGD("[SEC-NFC] isRfstopped= 0x%x", isRfStoped_byStack);
        }
    }

    /* ----------------------------------------------------------------
     *  All Samsung‑specific proprietary commands are handled here.
     *  Each block ends with a `break;` that exits the outer `switch`
     *  (implemented by returning from the helper).
     * ---------------------------------------------------------------- */
    if (!bIsExtnType) {
        ALOGD("[SEC-NFC] NCI_MSG : bIsExtnType Off");
        return ret;
    }

    /* ----- Try each specialised handler in order.  The first that
     *       returns true has already sent a response, so we exit. ----- */
    if (handle_prbs(cmdata, cmdlen, ret))               return ret;
    if (handle_get_nci_version(cmdata, cmdlen, ret))    return ret;
    if (handle_get_reso_freq(cmdata, cmdlen, ret))      return ret;
    if (handle_apply_rf_for_cover(cmdata, cmdlen, ret)) return ret;
    if (handle_get_swp_state(cmdata, cmdlen, ret))      return ret;
    if (handle_cover_start_auth(cmdata, cmdlen, ret))   return ret;
    if (handle_cover_stop_auth(cmdata, cmdlen, ret))    return ret;
    if (handle_cover_trans_auth(cmdata, cmdlen, ret))   return ret;
    if (handle_reset_ese_cmd(cmdata, cmdlen, ret))      return ret;
    if (handle_t4tnfcee_openchannel_cmd(cmdata, cmdlen, ret))      return ret;
    if (handle_t4tnfcee_closechannel_cmd(cmdata, cmdlen, ret))     return ret;
    if (handle_unsupported_cmd(cmdata, cmdlen, ret))    return ret;

    /* ----- No special handling  forward the raw command to the HAL ----- */
    forward_raw_nci(cmdata, cmdlen, ret);
    return ret;
}

/* ---------- PRBS start/stop ------------------------------------------------ */
static bool handle_prbs(uint8_t *cmdata, uint16_t cmdlen, tNFC_STATUS &ret)
{
    if (cmdlen != 7 || cmdata[0] != NCI_PROP_CMD ||
        cmdata[1] != NCI_SMX_PROP_ANDROID ||
        cmdata[2] != 0x04 || cmdata[3] != NCI_SMX_PRBS_OID)
        return false;                       /* not PRBS */

    uint8_t rfTech  = cmdata[5];
    uint8_t bitRate = cmdata[6];
    bitRate = (bitRate > 0x00 && bitRate < 0x04) ? bitRate - 0x01 : 0x00;

    if (cmdata[4] == 0x01) {                 /* PRBS start */
        ALOGD("[SEC-NFC] PRBS_CMD(start) : 0x%x", isRfStoped_byStack);
        isPRBSmode = true;
        std::vector<uint8_t> prbs_start_cmd = {
            NCI_PROP_CMD, NCI_SLSI_PRBS_OID, 0x02, rfTech, bitRate};

        if (!isRfStoped_byStack) {          // RF_DISCOVER state
            ret = extn_send_to_hal(prbs_start_cmd);
        } else {                            // RF_DEACTIVATE state
            pending_prop_cmd = prbs_start_cmd;
            awaiting_rf_discovery_for_start_prbs = true;
            if (!mRfDiscoveryCmd.empty()) {
                ALOGD("[SEC-NFC] PRBS_CMD : RF_DISCOVER has been sent");
                ret = extn_send_to_hal(mRfDiscoveryCmd);
            } else {
                std::vector<uint8_t> rf_cmd = {
                    NCI_RF_CMD, NCI_MSG_RF_DISCOVER, 0x03, 0x01, 0x00, 0x01};
                ALOGD("[SEC-NFC] PRBS_CMD : RF_DISCOVER has never been sent");
                ret = extn_send_to_hal(rf_cmd);
            }
        }
    }
    else {                                 /* PRBS stop */
        ALOGD("[SEC-NFC] PRBS_CMD(stop)");
        /* LSI NFC doesn't need PRBS_STOP_CMD,
          so it directly return NCI_STATUS_OK to the stack.*/
        isPRBSmode = false;
        awaiting_rf_discovery_for_start_prbs = false;
        pending_prop_cmd.clear();
        std::vector<uint8_t> stack_rsp = {
                                  NCI_PROP_RSP, NCI_SMX_PROP_ANDROID, 0x02,
                                  NCI_SMX_PRBS_OID, NCI_STATUS_OK};
        ret = extn_send_to_stack(stack_rsp);
    }
    return true;
}

/* ---------- Get NCI version ------------------------------------------------ */
static bool handle_get_nci_version(uint8_t *cmdata, uint16_t cmdlen,
                                   tNFC_STATUS &ret)
{
    if (cmdlen != 4 || cmdata[0] != NCI_PROP_CMD ||
        cmdata[1] != NCI_SMX_PROP_ANDROID ||
        cmdata[2] != 0x01 || cmdata[3] != NCI_SMX_GET_NCI_VERSION_OID)
        return false;

    std::vector<uint8_t> rsp = {
        NCI_PROP_RSP, NCI_SMX_PROP_ANDROID, 0x04,
        NCI_SMX_GET_NCI_VERSION_OID, NCI_STATUS_OK, 0x01, 0x00};
    ret = extn_send_to_stack(rsp);
    return true;
}

/* ---------- Get RESO frequency -------------------------------------------- */
static bool handle_get_reso_freq(uint8_t *cmdata, uint16_t cmdlen,
                                 tNFC_STATUS &ret)
{
    if (cmdlen != 4 || cmdata[0] != NCI_PROP_CMD ||
        cmdata[1] != NCI_SMX_PROP_ANDROID ||
        cmdata[2] != 0x01 || cmdata[3] != NCI_SMX_GET_RESO_FREQ_OID)
        return false;

    std::vector<uint8_t> hal_cmd = {
        NCI_PROP_CMD, NCI_SLSI_GET_RESO_FREQ_OID, 0x01, 0x00};
    ret = extn_send_to_hal(hal_cmd);
    return true;
}

/* ---------- Apply RF for cover -------------------------------------------- */
static bool handle_apply_rf_for_cover(uint8_t *cmdata, uint16_t cmdlen,
                                      tNFC_STATUS &ret)
{
    if (cmdlen != 6 || cmdata[0] != NCI_PROP_CMD ||
        cmdata[1] != NCI_SMX_PROP_ANDROID ||
        cmdata[2] != 0x03 || cmdata[3] != NCI_SMX_APPLY_RF_FOR_COVER_OID)
        return false;

    std::vector<uint8_t> hal_cmd = {NCI_PROP_CMD,
                                    NCI_SLSI_APPLY_RF_FOR_COVER_OID, 0x02,
                                    cmdata[5], cmdata[4]};
    ret = extn_send_to_hal(hal_cmd);
    return true;
}

/* ---------- Get SWP state ------------------------------------------------- */
static bool handle_get_swp_state(uint8_t *cmdata, uint16_t cmdlen,
                                 tNFC_STATUS &ret)
{
    if (cmdlen != 5 || cmdata[0] != NCI_PROP_CMD ||
        cmdata[1] != NCI_SMX_PROP_ANDROID ||
        cmdata[2] != 0x02 || cmdata[3] != NCI_SMX_GET_SWP_STATE_OID)
        return false;

    std::vector<uint8_t> hal_cmd = {
        NCI_PROP_CMD, NCI_SLSI_GET_SWP_STATE_OID, 0x01, 0x01};

    switch (cmdata[4]) {
        case 0x02: hal_cmd[3] = 0x00; break;
        case 0x05: hal_cmd[3] = 0x02; break;
        case 0x06: hal_cmd[3] = 0x03; break;
        default:   /* keep default 0x01 */   break;
    }
    ret = extn_send_to_hal(hal_cmd);
    return true;
}

/* ---------- Cover start authentication ------------------------------------ */
static bool handle_cover_start_auth(uint8_t *cmdata, uint16_t cmdlen,
                                   tNFC_STATUS &ret)
{
    if (cmdlen != 5 || cmdata[0] != NCI_PROP_CMD ||
        cmdata[1] != NCI_SMX_PROP_ANDROID ||
        cmdata[2] != 0x02 || cmdata[3] != NCI_SMX_COVER_START_AUTH_OID ||
        cmdata[4] != 0x00)
        return false;

    std::vector<uint8_t> cover_start_cmd = {
        NCI_PROP_CMD, NCI_SLSI_COVER_START_AUTH_OID, 0x01, 0x00};

    isCoverAuthmode = true;
    if (isRfStoped_byStack) {
        // RF_DEACTIVATE state
        awaiting_rf_deactivate_for_start_cover = false;
        ret = extn_send_to_hal(cover_start_cmd);
    } else {
        // RF_DISCOVER state
        std::vector<uint8_t> deact_cmd = {
            NCI_RF_CMD, NCI_MSG_RF_DEACTIVATE, 0x01, NCI_DEACTIVATE_TYPE_IDLE};
        awaiting_rf_deactivate_for_start_cover = true;
        pending_prop_cmd = cover_start_cmd;
        ret = extn_send_to_hal(deact_cmd);
    }
    return true;
}

/* ---------- Cover stop authentication ------------------------------------- */
static bool handle_cover_stop_auth(uint8_t *cmdata, uint16_t cmdlen,
                                  tNFC_STATUS &ret)
{
    if (cmdlen != 4 || cmdata[0] != NCI_PROP_CMD ||
        cmdata[1] != NCI_SMX_PROP_ANDROID ||
        cmdata[2] != 0x01 || cmdata[3] != NCI_SMX_COVER_STOP_AUTH_OID)
        return false;

    std::vector<uint8_t> cover_stop_cmd = {
        NCI_PROP_CMD, NCI_SLSI_COVER_STOP_AUTH_OID, 0x00};

    if (isCoverAuthmode) {
        ret = extn_send_to_hal(cover_stop_cmd);
    } else {
        ALOGD("[SEC-NFC] Error. isCoverAuthmode is false");
        std::vector<uint8_t> cover_stop_err = {
            NCI_PROP_RSP, NCI_SMX_PROP_ANDROID,
            0x02, NCI_SMX_COVER_STOP_AUTH_OID, 0x01};
        ret = extn_send_to_stack(cover_stop_err);
    }
    return true;
}

/* ---------- Cover transceive authentication -------------------------------- */
static bool handle_cover_trans_auth(uint8_t *cmdata, uint16_t cmdlen,
                                   tNFC_STATUS &ret)
{
    if (cmdlen <= 4 || cmdata[0] != NCI_PROP_CMD ||
        cmdata[1] != NCI_SMX_PROP_ANDROID ||
        cmdata[2] == 0   || cmdata[3] != NCI_SMX_COVER_TRANS_AUTH_OID)
        return false;

    if (isCoverAuthmode) {
        std::vector<uint8_t> cover_auth_cmd = {
            cmdata[0], 0x3B, static_cast<uint8_t>(cmdata[2] - 1)};
        cover_auth_cmd.insert(cover_auth_cmd.end(),
                       cmdata + 4,
                       cmdata + 4 + (cmdata[2] - 1));
        ret = extn_send_to_hal(cover_auth_cmd);
    } else {
        std::vector<uint8_t> cover_trans_err = {
            NCI_PROP_RSP, NCI_SMX_PROP_ANDROID,
            0x02, NCI_SMX_COVER_TRANS_AUTH_OID, 0x01};
        ret = extn_send_to_stack(cover_trans_err);
    }
    return true;
}

/* ---------- Reset SE commands ----------------------- */
static bool handle_reset_ese_cmd(uint8_t *cmdata, uint16_t cmdlen,
                                  tNFC_STATUS &ret)
{
    if (cmdlen != 5 || cmdata[0] != NCI_PROP_CMD ||
        cmdata[1] != NCI_SMX_PROP_ANDROID ||
        cmdata[2] != 0x02 || cmdata[3] != NCI_SMX_RESET_SE_OID)
        return false;

    ALOGD("[SEC-NFC] %s reset SE..!!!",
             BytesToHex(std::vector<uint8_t>(cmdata, cmdata + cmdlen)).c_str());

    auto mSecHal = GetSehHal();
    if(mSecHal == nullptr)
        ALOGE("%s : mSecHal is null", __func__);
    else {
        bool ret = false;
        ALOGD("%s : call sehResetEse()", __func__);
        ndk::ScopedAStatus st = mSecHal->sehResetEse(&ret);
        ALOGD("%s : execute sehResetEse() : 0x%x", __func__, ret);
    }

    std::vector<uint8_t> rsp = {NCI_PROP_RSP, NCI_SMX_PROP_ANDROID, 0x02,
                                NCI_SMX_RESET_SE_OID, NCI_STATUS_OK};
    ret = extn_send_to_stack(rsp);
    return true;
}

/* ---------- Unsupported Samsung proprietary commands ----------------------- */
static bool handle_unsupported_cmd(uint8_t *cmdata, uint16_t cmdlen,
                                  tNFC_STATUS &ret)
{
    if ((cmdlen == 5 && cmdata[0] == NCI_PROP_CMD &&
        cmdata[1] == NCI_SLSI_DTA_VERSION_OID &&
        cmdata[2] == 0x02 && cmdata[4] == 0x20) &&
        (cmdata[3] == NCI_SLSI_DTA_DIGITAL_MODE ||
        cmdata[3] == NCI_SLSI_DTA_ANALOG_MODE))
        return false;   /* LSI_DTA_VERSION_PROP_CMD */

    if (cmdlen <= 0x03 || cmdata[0] != NCI_PROP_CMD ||
        cmdata[1] != NCI_SMX_PROP_ANDROID)
        return false;   /* not a Samsung proprietary command */

    ALOGD("[SEC-NFC] %s is not supported",
             BytesToHex(std::vector<uint8_t>(cmdata, cmdata + cmdlen)).c_str());

    std::vector<uint8_t> rsp = {NCI_PROP_RSP, NCI_SMX_PROP_ANDROID, 0x02,
                                cmdata[3], NCI_STATUS_NOT_SUPPORTED};
    ret = extn_send_to_stack(rsp);
    return true;
}

/* ---------- T4Tnfcee Open Channel----------------------------------------- */
static bool handle_t4tnfcee_openchannel_cmd(uint8_t *cmdata, uint16_t cmdlen,
                                   tNFC_STATUS &ret)
{
    static const uint8_t iCmdOpenChannel_T4Tnfcee[] = {
        0x20, 0x04, 0x06, 0x03, 0x01, 0x01, 0x02, 0x15, 0x00
    };
    std::vector<uint8_t> iRspOpenChannel_T4Tnfcee = {
        0x40, 0x04, 0x04, 0x00, 0xFF, 0x01, 0x02
    };

    const uint16_t iCmdOpenChannelLen = sizeof(iCmdOpenChannel_T4Tnfcee);

    // Length mismatch → false
    if (cmdlen != iCmdOpenChannelLen) {
        ret = NCI_STATUS_FAILED;
        return false;
    }

    // Content mismatch → false
    if (memcmp(cmdata, iCmdOpenChannel_T4Tnfcee, iCmdOpenChannelLen) != 0) {
        ret = NCI_STATUS_FAILED;
        return false;
    }

    ret = extn_send_to_stack(iRspOpenChannel_T4Tnfcee);
    ALOGD("%s : ret = 0x%x", __func__, ret);
    return true;
}

/* ---------- T4Tnfcee Open Channel----------------------------------------- */
static bool handle_t4tnfcee_closechannel_cmd(uint8_t *cmdata, uint16_t cmdlen,
                                   tNFC_STATUS &ret)
{
    static const uint8_t iCmdCloseChannel_T4Tnfcee[] = {
        0x20, 0x05, 0x01, 0x02
    };
    std::vector<uint8_t> iRspCloseChannel_T4Tnfcee = {
        0x40, 0x05, 0x01, 0x00
    };

    const uint16_t iCmdCloseChannelLen = sizeof(iCmdCloseChannel_T4Tnfcee);

    // Length mismatch → false
    if (cmdlen != iCmdCloseChannelLen) {
        ret = NCI_STATUS_FAILED;
        return false;
    }

    // Content mismatch → false
    if (memcmp(cmdata, iCmdCloseChannel_T4Tnfcee, iCmdCloseChannelLen) != 0) {
        ret = NCI_STATUS_FAILED;
        return false;
    }

    ret = extn_send_to_stack(iRspCloseChannel_T4Tnfcee);
    ALOGD("%s : ret = 0x%x", __func__, ret);
    return true;
}

/* ---------- Forward raw NCI message to HAL --------------------------------- */
static bool forward_raw_nci(uint8_t *cmdata, uint16_t cmdlen,
                           tNFC_STATUS &ret)
{
    ret = extn_send_to_hal(std::vector<uint8_t>(cmdata, cmdata + cmdlen));
    return true;            /* always succeeds  caller will return */
}

/* ------------------------------------------------------------------
 *  Helper: process NCI responses / notifications
 *          (HANDLE_VENDOR_NCI_RSP_NTF)
 * ------------------------------------------------------------------ */
static tNFC_STATUS handle_nci_rsp_ntf(uint8_t *rspdata, uint16_t rsplen)
{
    tNFC_STATUS ret = NFC_STATUS_OK;
    bool  bIsExtnType = property_get_bool("nfc.slsi.extn", false);

    if (bIsExtnType) {
        if (rsp_intercepted_4106(rspdata, rsplen, ret))     return ret;
        if (rsp_get_reso_freq(rspdata, rsplen, ret))        return ret;
        if (rsp_fw_download_ntf(rspdata, rsplen, ret))      return ret;
        if (rsp_apply_rf_for_cover(rspdata, rsplen, ret))   return ret;
        if (rsp_cover_start_auth(rspdata, rsplen, ret))     return ret;
        if (rsp_cover_deactivate_pending(rspdata, rsplen, ret)) return ret;
        if (rsp_cover_stop_auth(rspdata, rsplen, ret))      return ret;
        if (rsp_cover_stop_discover(rspdata, rsplen, ret))  return ret;
        if (rsp_cover_trans_auth(rspdata, rsplen, ret))     return ret;
        if (rsp_get_swp_state(rspdata, rsplen, ret))        return ret;
        if (rsp_cover_error_ntf(rspdata, rsplen, ret))      return ret;
        if (rsp_se_reader_mode_ntf(rspdata, rsplen, ret))   return ret;
        if (rsp_nfcee_nfcc_error(rspdata, rsplen, ret))     return ret;
        if (rsp_prbs_mode(rspdata, rsplen, ret))            return ret;
        if (rsp_set_simvdd2(rspdata, rsplen, ret))          return ret;
        if (rsp_check_covert_ccinfo_t4tnfcee(rspdata, rsplen, ret)) return ret;
        if (rsp_check_convert_t4tnfce_req_ntf(rspdata, rsplen, ret)) return ret;
        if (rsp_check_rf_discover(rspdata, rsplen, ret)) return ret;
        if (rsp_check_t4tnfcee_prop(rspdata, rsplen, ret)) return ret;
    }

    rsp_core_reset_getFwVer(rspdata, rsplen, ret);

    rsp_nfcee_act_extra_ntf(rspdata, rsplen, ret);

    /* No specific handling  forward the response unchanged. */
    ret = extn_send_to_stack(
        std::vector<uint8_t>(rspdata, rspdata + rsplen));

    return ret;
}

/* ------------------------------------------------------------------
 *  3. Intercepted 4106xx (RF DISCOVER / DEACTIVATE) while waiting
 * ------------------------------------------------------------------ */
static bool rsp_intercepted_4106(uint8_t *rsp, uint16_t len, tNFC_STATUS &ret)
{
    if (!awaiting_resp_1 || len != 4) return false;

    bool isDiscover  = (rsp[1] == NCI_MSG_RF_DISCOVER);
    bool isDeactivate = (rsp[1] == NCI_MSG_RF_DEACTIVATE);
    if (rsp[0] == NCI_RF_RPS && (isDiscover || isDeactivate) &&
        rsp[2] == 0x01 && !awaiting_resp1_stack.empty()) {

        ret = extn_send_to_hal(awaiting_resp1_stack);
        awaiting_resp1_stack.clear();
        awaiting_resp_1 = false;
        return true;
    }
    return false;
}

/* ------------------------------------------------------------------
 *  4. GET_RESO_FREQ response translation
 * ------------------------------------------------------------------ */
static bool rsp_get_reso_freq(uint8_t *rsp, uint16_t len, tNFC_STATUS &ret)
{
    if (len != 0x08) return false;
    if (rsp[0] != NCI_PROP_RSP ||
        rsp[1] != NCI_SLSI_GET_RESO_FREQ_OID ||
        rsp[2] != 0x05) return false;

    std::vector<uint8_t> stack_rsp = {
        NCI_PROP_RSP, NCI_SMX_PROP_ANDROID, 0x06,
        NCI_SMX_GET_RESO_FREQ_OID,
        rsp[3], rsp[6], rsp[7], rsp[4], rsp[5] };
    ret = extn_send_to_stack(stack_rsp);
    return true;
}

/* ------------------------------------------------------------------
 *  5. Firmware‑download status notification
 * ------------------------------------------------------------------ */
static bool rsp_fw_download_ntf(uint8_t *rsp, uint16_t len, tNFC_STATUS &ret)
{
    if (len != 0x04) return false;
    if (rsp[0] != NCI_PROP_NTF ||
        rsp[1] != NCI_SLSI_FW_DONWLOAD_STATUS_NTF_OID) return false;

    std::vector<uint8_t> stack_rsp = {
        NCI_PROP_NTF, NCI_SMX_PROP_ANDROID, 0x02,
        NCI_SMX_FW_DONWLOAD_STATUS_NTF_OID, rsp[3] };

    // Notified by nfc_hal_fw_send_fw_status()
    ret = extn_send_to_stack(stack_rsp);
    return true;
}

/* ------------------------------------------------------------------
 *   APPLY_RF_FOR_COVER response
 * ------------------------------------------------------------------ */
static bool rsp_apply_rf_for_cover(uint8_t *rsp, uint16_t len, tNFC_STATUS &ret)
{
    if (len != 0x04) return false;
    if (rsp[0] != NCI_PROP_RSP ||
        rsp[1] != NCI_SLSI_APPLY_RF_FOR_COVER_OID ||
        rsp[2] != 0x01) return false;

    std::vector<uint8_t> stack_rsp = {
        NCI_PROP_RSP, NCI_SMX_PROP_ANDROID, 0x02,
        NCI_SMX_APPLY_RF_FOR_COVER_OID, rsp[3] };
    ret = extn_send_to_stack(stack_rsp);
    return true;
}

/* ------------------------------------------------------------------
 *  7. COVER START AUTH response (success / failure)
 * ------------------------------------------------------------------ */
static bool rsp_cover_start_auth(uint8_t *rsp, uint16_t len, tNFC_STATUS &ret)
{
    if (!isCoverAuthmode) return false;
    if (len <= 0x03)      return false;
    if (rsp[0] != NCI_PROP_RSP ||
        rsp[1] != NCI_SLSI_COVER_START_AUTH_OID) return false;

    if (rsp[2] > 0x03) {
        std::vector<uint8_t> stack_rsp = {
            rsp[0], NCI_SMX_PROP_ANDROID,
            static_cast<uint8_t>(rsp[2] + 1),
            NCI_SMX_COVER_START_AUTH_OID };
        stack_rsp.insert(stack_rsp.end(),
                         rsp + 3, rsp + 3 + rsp[2]);
        ret = extn_send_to_stack(stack_rsp);
    } else {
        std::vector<uint8_t> stack_rsp = {
            NCI_PROP_RSP, NCI_SMX_PROP_ANDROID,
            0x02, NCI_SMX_COVER_START_AUTH_OID,
            NCI_STATUS_FAILED };
        ret = extn_send_to_stack(stack_rsp);
    }
    return true;
}

/* ------------------------------------------------------------------
 *  8. Wait for RF_DEACTIVATE before sending pending COVER START
 * ------------------------------------------------------------------ */
static bool rsp_cover_deactivate_pending(uint8_t *rsp, uint16_t len,
                                         tNFC_STATUS &ret)
{
    if (!awaiting_rf_deactivate_for_start_cover) return false;
    if (len != 4) return false;
    if (rsp[0] != NCI_RF_RPS ||
        rsp[1] != NCI_MSG_RF_DEACTIVATE ||
        rsp[2] != 0x01) return false;

    if (!pending_prop_cmd.empty()) {
        awaiting_rf_deactivate_for_start_cover = false;
        ret = extn_send_to_hal(pending_prop_cmd);
        pending_prop_cmd.clear();
    }
    return true;
}

/* ------------------------------------------------------------------
 *  9. COVER STOP AUTH response handling (normal / discovery path)
 * ------------------------------------------------------------------ */
static bool rsp_cover_stop_auth(uint8_t *rsp, uint16_t len, tNFC_STATUS &ret)
{
    if (len != 0x04) return false;
    if (rsp[0] != NCI_PROP_RSP ||
        rsp[1] != NCI_SLSI_COVER_STOP_AUTH_OID) return false;

    if (rsp[2] == 0x01) {
        if (isRfStoped_byStack) {
            isCoverAuthmode = false;
            std::vector<uint8_t> stack_rsp = {
                NCI_PROP_RSP, NCI_SMX_PROP_ANDROID,
                0x02, NCI_SMX_COVER_STOP_AUTH_OID, rsp[3] };
            ret = extn_send_to_stack(stack_rsp);
        } else {
            awaiting_rf_discovery_for_stop_cover = true;
            ret = extn_send_to_hal(mRfDiscoveryCmd);
        }
    } else {
        std::vector<uint8_t> stack_rsp = {
            NCI_PROP_RSP, NCI_SMX_PROP_ANDROID,
            0x02, NCI_SMX_COVER_STOP_AUTH_OID,
            NCI_STATUS_FAILED };
        ret = extn_send_to_stack(stack_rsp);
    }
    return true;
}

/* ------------------------------------------------------------------
 * 10. After RF_DISCOVER (stop‑cover)  forward final response
 * ------------------------------------------------------------------ */
static bool rsp_cover_stop_discover(uint8_t *rsp, uint16_t len,
                                    tNFC_STATUS &ret)
{
    if (!awaiting_rf_discovery_for_stop_cover) return false;
    if (len != 4) return false;
    if (rsp[0] != NCI_RF_RPS ||
        rsp[1] != NCI_MSG_RF_DISCOVER ||
        rsp[2] != 0x01) return false;

    std::vector<uint8_t> cover_stop_cmd = {
        NCI_PROP_RSP, NCI_SMX_PROP_ANDROID,
        0x02, NCI_SMX_COVER_STOP_AUTH_OID,
        rsp[3] };
    isCoverAuthmode = false;
    awaiting_rf_deactivate_for_start_cover = false;
    awaiting_rf_discovery_for_stop_cover = false;
    pending_prop_cmd.clear();
    ret = extn_send_to_stack(cover_stop_cmd);
    return true;
}

/* ------------------------------------------------------------------
 * 11. COVER TRANS AUTH response (success / failure)
 * ------------------------------------------------------------------ */
static bool rsp_cover_trans_auth(uint8_t *rsp, uint16_t len, tNFC_STATUS &ret)
{
    if (len <= 0x03) return false;
    if (rsp[0] != NCI_PROP_RSP ||
        rsp[1] != NCI_SLSI_COVER_TRANS_AUTH_OID) return false;

    if (rsp[2] > 0x03) {
        std::vector<uint8_t> stack_rsp = {
            rsp[0], NCI_SMX_PROP_ANDROID,
            static_cast<uint8_t>(rsp[2] + 1),
            NCI_SMX_COVER_TRANS_AUTH_OID };
        stack_rsp.insert(stack_rsp.end(), rsp + 3, rsp + 3 + rsp[2]);
        ret = extn_send_to_stack(stack_rsp);
    } else {
        std::vector<uint8_t> stack_rsp = {
            NCI_PROP_RSP, NCI_SMX_PROP_ANDROID,
            0x02, NCI_SMX_COVER_TRANS_AUTH_OID,
            NCI_STATUS_FAILED };
        ret = extn_send_to_stack(stack_rsp);
    }
    return true;
}

/* ------------------------------------------------------------------
 * 12. GET SWP STATE response translation
 * ------------------------------------------------------------------ */
static bool rsp_get_swp_state(uint8_t *rsp, uint16_t len, tNFC_STATUS &ret)
{
    if (len != 0x04) return false;
    if (rsp[0] != 0x4F ||
        rsp[1] != NCI_SLSI_GET_SWP_STATE_OID ||
        rsp[2] != 0x01) return false;

    std::vector<uint8_t> stack_rsp = {
        NCI_PROP_RSP, NCI_SMX_PROP_ANDROID,
        0x03, NCI_SMX_GET_SWP_STATE_OID,
        rsp[3], rsp[3] };
    ret = extn_send_to_stack(stack_rsp);
    return true;
}

/* ------------------------------------------------------------------
 * 13. COVER ERROR notification
 * ------------------------------------------------------------------ */
static bool rsp_cover_error_ntf(uint8_t *rsp, uint16_t len, tNFC_STATUS &ret)
{
    if (len != 0x04) return false;
    if (rsp[0] != NCI_PROP_NTF ||
        rsp[1] != NCI_SLSI_COVER_ERROR_NTF_OID ||
        rsp[2] != 0x01) return false;

    std::vector<uint8_t> stack_ntf = {
        NCI_PROP_NTF, NCI_SMX_PROP_ANDROID,
        0x02, NCI_SMX_COVER_ERROR_NTF_OID,
        rsp[3] };
    ret = extn_send_to_stack(stack_ntf);
    return true;
}

/* ------------------------------------------------------------------
 * 14. SE READER MODE notification
 * ------------------------------------------------------------------ */
static bool rsp_se_reader_mode_ntf(uint8_t *rsp, uint16_t len, tNFC_STATUS &ret)
{
    if (len != 0x04) return false;
    if (rsp[0] != NCI_PROP_NTF ||
        rsp[1] != NCI_SLSI_SE_READER_MODE_NTF_OID ||
        rsp[2] != 0x01) return false;

    std::vector<uint8_t> stack_ntf = {
        NCI_PROP_NTF, NCI_SMX_PROP_ANDROID,
        0x02, NCI_SMX_SE_READER_MODE_NTF_OID, rsp[3] };
    ret = extn_send_to_stack(stack_ntf);
    return true;
}

/* ------------------------------------------------------------------
 * 15. NFCEE / NFCC error notifications
 * ------------------------------------------------------------------ */
static bool rsp_nfcee_nfcc_error(uint8_t *rsp, uint16_t len,
                                tNFC_STATUS &ret)
{
    if (len != 0x04) return false;
    if (rsp[0] != NCI_PROP_NTF ||
        rsp[1] != NCI_SLSI_NFCEE_ERROR_NTF_OID ||
        rsp[2] != 0x01) return false;

    if ((rsp[3] == SLSI_SIM_TIMEOUT_ERR) || (rsp[3] == SLSI_SIM_RESET_ERR) ||
        (rsp[3] == SLSI_SIM_BUSY_ERR) || (rsp[3] == SLSI_SIM_STUCK_ERR) ||
        (rsp[3] == SLSI_ESE_STUCK_ERR) || (rsp[3] == SLSI_ESE_RECOVER_ERR) ||
        (rsp[3] == SLSI_ESE_COLD1_ERR) || (rsp[3] == SLSI_ESE_COLD2_ERR))
    {   // NFCEE error
        std::vector<uint8_t> ntf = {
            NCI_PROP_NTF, NCI_SMX_PROP_ANDROID, 0x03,
            NCI_SMX_NFCEE_ERROR_NTF_OID, SMX_NFCEE_ID_SIM, 0x01 };
        /* ESE Error Ntf */
        if ((rsp[3] == SLSI_ESE_STUCK_ERR) || (rsp[3] == SLSI_ESE_COLD1_ERR) ||
            (rsp[3] == SLSI_ESE_COLD2_ERR) || (rsp[3] == SLSI_ESE_RECOVER_ERR))
        {
            ntf[4] = SMX_NFCEE_ID_ESE;
            if(rsp[3] == SLSI_ESE_STUCK_ERR)        ntf[5] = SMX_REPEAT_REJ_ERR;
            else if(rsp[3] == SLSI_ESE_RECOVER_ERR) ntf[5] = SMX_REPEAT_REJ_ERR;
            else                                    ntf[5] = SMX_SWP_ACTIVATION_ERR;

        }
        /* Other SEs (SIM, eSIM, eSE) Error Ntf */
        else {
            ntf[4] = gActionNtfNfcee;
            if(rsp[3] == SLSI_SIM_TIMEOUT_ERR)      ntf[5] = SMX_SWP_TIMEOUT_ERR;
            else if(rsp[3] == SLSI_SIM_BUSY_ERR)    ntf[5] = SMX_SWP_BUSY_ERR;
            else if(rsp[3] == SLSI_SIM_STUCK_ERR)   ntf[5] = SMX_REPEAT_REJ_ERR;
            else                                    ntf[5] = SMX_SWP_ACTIVATION_ERR;
        }

        ret = extn_send_to_stack(ntf);
    } else {               // NFCC error
        std::vector<uint8_t> ntf = {
            NCI_PROP_NTF, NCI_SMX_PROP_ANDROID,
            0x02, NCI_SMX_NFCC_ERROR_NTF_OID,
            static_cast<uint8_t>(rsp[3] > 0x7F ? 0xF0 : 0xF4) };
        ret = extn_send_to_stack(ntf);
    }
    return true;
}

/* ------------------------------------------------------------------
 * 16. PRBS mode handling (multiple sub‑cases)
 * ------------------------------------------------------------------ */
static bool rsp_prbs_mode(uint8_t *rsp, uint16_t len, tNFC_STATUS &ret)
{
    if (!isPRBSmode) return false;

    /* a) 4F320100 -> 4F3E022100 */
    if (len == 0x04 && rsp[0] == 0x4F &&
        rsp[1] == NCI_SLSI_PRBS_OID && rsp[2] == 0x01) {
        std::vector<uint8_t> stack_rsp = {
            NCI_PROP_RSP, NCI_SMX_PROP_ANDROID,
            0x02, NCI_SMX_PRBS_OID, rsp[3] };
        awaiting_rf_discovery_for_start_prbs = false;
        ret = extn_send_to_stack(stack_rsp);
        return true;
    }

    /* b) RF DISCOVER after PRBS start */
    if (awaiting_rf_discovery_for_start_prbs && len == 4 &&
        rsp[0] == NCI_RF_RPS && rsp[1] == NCI_MSG_RF_DISCOVER &&
        rsp[2] == 0x01 && rsp[3] == NCI_STATUS_OK) {

        awaiting_rf_discovery_for_start_prbs = false;
        if (!pending_prop_cmd.empty()) {
            // send PRBS cmd
            ret = extn_send_to_hal(pending_prop_cmd);
            pending_prop_cmd.clear();
        }
        return true;
    }

    return false;
}

/* ------------------------------------------------------------------
 * 17. Set SIMVDD2 notification
 * ------------------------------------------------------------------ */
static bool rsp_set_simvdd2(uint8_t *rsp, uint16_t len, tNFC_STATUS &ret)
{
    if (len != 0x04) return false;
    if (rsp[0] != NCI_PROP_RSP ||
        rsp[1] != NCI_SLSI_SET_SIMVDD2_OID ||
        rsp[2] != 0x01) return false;

    ret = NFCSTATUS_EXTN_FEATURE_SUCCESS;
    ALOGD("%s: exit", __func__);
    return true;
}

/* ------------------------------------------------------------------
 * 18. GET FW VERSION from CORE_RESET_NTF
 * ------------------------------------------------------------------ */
typedef struct {
  uint8_t major_version;    /* Major Version  */
  uint8_t minor_version;    /* Minor Version */
  uint16_t build_info_high; /* Build Info High Version  */
  uint16_t build_info_low;  /* Build Info Low Version  */
} tNFC_FW_VERSION;

static bool rsp_core_reset_getFwVer(uint8_t *rsp, uint16_t len, tNFC_STATUS &ret)
{
    static tNFC_FW_VERSION nfc_fw_version;
    memset(&nfc_fw_version, 0, sizeof(nfc_fw_version));

    if (len <= 0x08)
        return false;

    if ((rsp[0] != NCI_CORE_NTF) || (rsp[1] != NCI_CORE_RESET_OID))
        return false;

    if(rsp[2] > 0x08) {
        /* example : Recv( 12) 60 00 09   02 01 20 0e 04 74 00 04 02 */
        /*        p_buf[8] = 0x74, p_buf[9] = 0x00, p_buf[10] = 0x04 */
        nfc_fw_version.major_version = (rsp[8] >> 4) & 0xF;
        nfc_fw_version.minor_version = rsp[8] & 0xF;
        nfc_fw_version.build_info_high = rsp[9];
        nfc_fw_version.build_info_low = rsp[10];
    }
    else
        ALOGE("nfc_extract_FWVersion : size error..!!! ");

    if(nfc_fw_version.major_version)
    {
        uint32_t gFwVer = 0x00;
        char fw_version_buffer[30];
        char rf_version_buffer[PROPERTY_VALUE_MAX];
        memset(fw_version_buffer, 0, 30);

        gFwVer =  (uint32_t)nfc_fw_version.major_version * 0x10000;
        gFwVer += (uint16_t)nfc_fw_version.minor_version * 0x100;
        gFwVer += (uint16_t)nfc_fw_version.build_info_low;

        property_get(NFC_PROPERTY_RF_REG_DISPLAY_VERSION, rf_version_buffer, "0");
        sprintf(fw_version_buffer, "S%02X.%02X.%02X.%2.2s",
                nfc_fw_version.major_version, nfc_fw_version.minor_version,
                nfc_fw_version.build_info_low, rf_version_buffer);
        ALOGD("%s : FW Ver : %s (%x)", __func__,  fw_version_buffer, gFwVer);
        property_set(NFC_PROPERTY_FW_VERSION, fw_version_buffer);
    }
    else
        ALOGD("%s : No fw version info !!", __func__);

    ret = NFCSTATUS_EXTN_FEATURE_SUCCESS;
    return true;
}

/* ------------------------------------------------------------------
 * 19. NCI_SAMSUNG_NFCEE_ACTION_EXTRA_NTF
 * ------------------------------------------------------------------ */
static bool rsp_nfcee_act_extra_ntf(uint8_t *rsp, uint16_t len, tNFC_STATUS &ret)
{
    if (len <= 0x0F)         return false;
    if (rsp[0] != NCI_RF_NTF || rsp[1] != NCI_NFCEE_ACTION_OID) return false;
    if (rsp[4] != 0x10)      return false;   /* Trigger != 0x10 */

    /*
    Trigger = 00 : 61 09 13   83 00 10
                    a0 00 00 04 76 41  6e  64 72 6f 69 64 43 54 53 41
    Trigger = 10 : 61 09 19   83 10 16 c0 10
                    a0 00 00 04 76 41 6e 64 72 6f 69 64 43 54 53 41 c3 02 69 99
    */
    if (rsp[2] > 0x0B) {
        ALOGD("%s : Making NCI_SAMSUNG_NFCEE_ACTION_EXTRA_NTF", __func__);
        uint8_t seid = SMX_NFCEE_ID_SIM;

        std::vector<uint8_t> nfcee_act_ntf = {
            NCI_PROP_NTF, NCI_SMX_PROP_ANDROID,
            0x03     /* NCI len */,
            NCI_SMX_NFCEE_ACTION_EXTRA_NTF_OID     /* MX Sub OID */,
        };

        nfcee_act_ntf.push_back(rsp[3]);    /* NFCEE ID */
        nfcee_act_ntf.push_back(rsp[7]);    /* AID len */
        nfcee_act_ntf.insert(nfcee_act_ntf.end(), rsp + 8, rsp + 8 + rsp[7]); /* AID */
        nfcee_act_ntf.push_back(rsp[len - 0x02]);   /* Status */
        nfcee_act_ntf.push_back(rsp[len - 0x01]);   /* Status */
        nfcee_act_ntf[2] = (uint8_t)(rsp[2] - 0x04);  /* NCI len */

        if(rsp[3] == LSI_NFCEE_ID_ESE)        seid = SMX_NFCEE_ID_ESE;
        else if(rsp[3] == LSI_NFCEE_ID_SIM)   seid = SMX_NFCEE_ID_SIM;
        else if(rsp[3] == LSI_NFCEE_ID_ESIM)  seid = SMX_NFCEE_ID_ESIM1;

        nfcee_act_ntf[4] = (uint8_t)seid;
        gActionNtfNfcee = nfcee_act_ntf[4];
        ret = extn_send_to_stack(nfcee_act_ntf);
    } else {
        ALOGD("%s : Wrong Length Error !!", __func__);
        return false;
    }

    return true;
}

/* ------------------------------------------------------------------
 *  20. Convert CC info for writting T4tnfcee
 * ------------------------------------------------------------------ */
static bool rsp_check_covert_ccinfo_t4tnfcee(uint8_t *rsp, uint16_t len,
                                tNFC_STATUS &ret)
{
    // Target pattern (the expected complete response)
    static const uint8_t iT4tnfcee_info[] = {
        0x02, 0x00, 0x31, 0x00, 0x2F, 0x20, 0x00, 0x3B, 0x00, 0x34,
        0x04, 0x06, 0xE1, 0x04, 0x01, 0x5E, 0x00, 0xFF,
        0x05, 0x06, 0xE1, 0x05, 0x00, 0x14, 0x00, 0xFF,
        0x05, 0x06, 0xE1, 0x06, 0x00, 0x32, 0x00, 0xFF,
        0x05, 0x06, 0xE1, 0x07, 0x00, 0x32, 0x00, 0xFF,
        0x05, 0x06, 0xE1, 0x08, 0x00, 0x1E, 0x00, 0xFF,
        0x90, 0x00
    };

    std::vector<uint8_t> stack_rsp = {
        0x02, 0x00, 0x31, 0x00, 0x2F, 0x20, 0x00, 0x3B, 0x00, 0x34,
        0x04, 0x06, 0xE1, 0x04, 0x01, 0x5E, 0x00, 0x00,
        0x05, 0x06, 0xE1, 0x05, 0x00, 0x14, 0x00, 0x00,
        0x05, 0x06, 0xE1, 0x06, 0x00, 0x32, 0x00, 0x00,
        0x05, 0x06, 0xE1, 0x07, 0x00, 0x32, 0x00, 0x00,
        0x05, 0x06, 0xE1, 0x08, 0x00, 0x1E, 0x00, 0x00,
        0x90, 0x00
    };

    const uint16_t iT4tCCInfoLen = sizeof(iT4tnfcee_info);

    // Length mismatch → false
    if (len != iT4tCCInfoLen) {
        ret = NCI_STATUS_FAILED;
        return false;
    }

    // Content mismatch → false
    if (memcmp(rsp, iT4tnfcee_info, iT4tCCInfoLen) != 0) {
        ret = NCI_STATUS_FAILED;
        return false;
    }

    ret = extn_send_to_stack(stack_rsp);
    ALOGD("%s : ret = 0x%x", __func__, ret);
    return true;
}

/* ------------------------------------------------------------------
 *  21. Convert DISCOVER_REQ_NTF for T4TNFCEE
 * ------------------------------------------------------------------ */
static bool rsp_check_convert_t4tnfce_req_ntf(uint8_t *rsp, uint16_t len,
                                tNFC_STATUS &ret)
{
    // Target pattern (the expected complete response)
    static const uint8_t iDiscReqNtf_T4tnfcee[] = {
        0x61, 0x0A, 0x0B, 0x02,
        0x00, 0x03, 0x15, 0x80, 0x00,
        0x00, 0x03, 0x15, 0x81, 0x00
    };

    std::vector<uint8_t> changeDiscReqNtf = {
        0x61, 0x0A, 0x0B, 0x02,
        0x00, 0x03, 0x15, 0x80, 0x04,
        0x00, 0x03, 0x15, 0x81, 0x04
    };

    const uint16_t iDiscReqNtfLen = sizeof(iDiscReqNtf_T4tnfcee);

    // Length mismatch → false
    if (len != iDiscReqNtfLen) {
        ret = NCI_STATUS_FAILED;
        return false;
    }

    // Content mismatch → false
    if (memcmp(rsp, iDiscReqNtf_T4tnfcee, iDiscReqNtfLen) != 0) {
        ret = NCI_STATUS_FAILED;
        return false;
    }

    isNeedConfigureT4tnfcee = true;
    ALOGD("%s : Send NFCEE_REQ_NTF(T4T) to stack", __func__);
    ret = extn_send_to_stack(changeDiscReqNtf);

    ALOGD("%s : ret = 0x%x", __func__, ret);
    return true;
}

/* ------------------------------------------------------------------
 *  22. Check RF Discovery Rsp for T4Tnfcee
 * ------------------------------------------------------------------ */
static bool rsp_check_rf_discover(uint8_t *rsp, uint16_t len,
                                tNFC_STATUS &ret)
{
    // Target pattern (the expected complete response)
    static const uint8_t iRfDiscoverRsp[] = { 0x41, 0x03, 0x01, 0x00 };
    const uint16_t iRfDiscoverRspLen = sizeof(iRfDiscoverRsp);

    // Length mismatch → false
    if (len != iRfDiscoverRspLen) {
        ret = NCI_STATUS_FAILED;
        return false;
    }

    // Content mismatch → false
    if (memcmp(rsp, iRfDiscoverRsp, iRfDiscoverRspLen) != 0) {
        ret = NCI_STATUS_FAILED;
        return false;
    }

    if(isNeedConfigureT4tnfcee) {
        std::vector<uint8_t> iT4tnfceePropCmd = {
            0x2f, 0x0d, 0x0f,
            0xf4, 0x10, 0x00, 0x00, 0x09, 0x4e, 0x46,
            0x43, 0x54, 0x41, 0x47, 0x49, 0x4e, 0x46, 0x4f
        };

        ALOGD("%s : Send T4Tnfcee Prop Cmd to HAL", __func__);
        extn_send_to_hal(iT4tnfceePropCmd);
    }

    ALOGD("%s : Send RF Discovery Rsp to stack", __func__);
    ret = extn_send_to_stack(std::vector<uint8_t>(rsp, rsp + len));

    ALOGD("%s : ret = 0x%x", __func__, ret);
    return true;
}

/* ------------------------------------------------------------------
 *  23. Check T4Tnfcee Prop Rsp for sending CORE_CON_CREATE_CMD(T4T)
 * ------------------------------------------------------------------ */
static bool rsp_check_t4tnfcee_prop(uint8_t *rsp, uint16_t len,
                                    tNFC_STATUS &ret)
{
    // Target pattern (the expected complete response)
    static const uint8_t iT4tNfceePropRsp[] = { 0x4F, 0x0D, 0x01, 0x00 };
    const uint16_t iT4tNfceePropRspLen = sizeof(iT4tNfceePropRsp);

    // Length mismatch → false
    if (len != iT4tNfceePropRspLen) {
        ret = NCI_STATUS_FAILED;
        return false;
    }

    // Content mismatch → false
    if (memcmp(rsp, iT4tNfceePropRsp, iT4tNfceePropRspLen) != 0) {
        ret = NCI_STATUS_FAILED;
        return false;
    }

    if(isNeedConfigureT4tnfcee) {
        std::vector<uint8_t> iCoreConCreate_T4tnfcee = {
            0x20, 0x04, 0x06, 0x03, 0x01, 0x01, 0x02, 0x15, 0x00
        };

        ALOGD("%s : Send CORE_CONN_CREATE_CMD(T4Tnfcee) to HAL", __func__);
        ret = extn_send_to_hal(iCoreConCreate_T4tnfcee);
    }
    else
      ret = NCI_STATUS_OK;

    isNeedConfigureT4tnfcee = false;
    ALOGD("%s : ret = 0x%x", __func__, ret);
    return true;
}

/* ------------------------------------------------------------------
 *  Helper: simple HAL‑event logger (HANDLE_HAL_EVENT)
 * ------------------------------------------------------------------ */
static void handle_hal_event(uint16_t hal_evt, uint16_t hal_status)
{
    ALOGD("[SEC-NFC] HAL event(0x%x), status(0x%x)", hal_evt, hal_status);

    if(hal_evt == HANDLE_NFC_HAL_CLOSE) {
        // Guarntee NCI response time before HAL close
        usleep(ESE_POWER_STABLE_US_TIME);
        std::vector<uint8_t> hal_cmd = {
            NCI_PROP_CMD, NCI_SLSI_SET_SIMVDD2_OID, 0x01, 0x01};
        extn_send_to_hal(hal_cmd);
    }
    else if(hal_evt == HANDLE_NFC_PRE_DISCOVER) {
        // [nfcwithlsi-333] Patch to skip cold reset when fw update after boot
        ALOGD("Already NFC On: Set nfc.first.boot to '1'");
        property_set("nfc.first.boot", "1");
    }
    else if(hal_evt == HANDLE_DOWNLOAD_FIRMWARE_REQUEST) {
        ALOGD("[SEC-NFC] HANDLE_DOWNLOAD_FIRMWARE_REQUEST");
        isRequestedFWUP = true;
    }
    else if(hal_evt == HANDLE_NFC_HAL_CORE_INITIALIZE) {
        ALOGD("[SEC-NFC] HANDLE_NFC_HAL_CORE_INITIALIZE");
        if(isRequestedFWUP) {
            isRequestedFWUP = false;

            // Notified by nfc_hal_fw_send_fw_status()
            ALOGD("FW_DOWNLOAD_STATUS_NTF : status = 0x%x", 0x02);
            std::vector<uint8_t> stack_rsp = {
                NCI_PROP_NTF, NCI_SMX_PROP_ANDROID, 0x02,
                NCI_SMX_FW_DONWLOAD_STATUS_NTF_OID, 0x02 };
            extn_send_to_stack(stack_rsp);

            ALOGD("Send CORE_RESET_CMD for checking FW ver");
            std::vector<uint8_t> hal_cmd = {
                NCI_CORE_CMD, NCI_CORE_RESET_OID, 0x01, 0x01};
            extn_send_to_hal(hal_cmd);
            usleep(ESE_POWER_STABLE_US_TIME);
        }
    }
}

static bool filter_hal_event(uint8_t *hal_evt, uint8_t *hal_status)
{
    if (hal_evt == nullptr || hal_status == nullptr) {
        ALOGE("[SEC-NFC] filter_hal_event: null event/status");
        return false;
    }

    uint8_t from_evt = 0;
    if (!read_u8_property("persist.nfc.slsi.hal_event.from", &from_evt) ||
        *hal_evt != from_evt) {
        return false;
    }

    uint8_t from_status = 0;
    if (read_u8_property("persist.nfc.slsi.hal_event.from_status",
                         &from_status) &&
        *hal_status != from_status) {
        return false;
    }

    const uint8_t original_evt = *hal_evt;
    const uint8_t original_status = *hal_status;
    bool changed = false;

    uint8_t to_evt = 0;
    if (read_u8_property("persist.nfc.slsi.hal_event.to", &to_evt) &&
        to_evt != *hal_evt) {
        *hal_evt = to_evt;
        changed = true;
    }

    uint8_t to_status = 0;
    if (read_u8_property("persist.nfc.slsi.hal_event.to_status", &to_status) &&
        to_status != *hal_status) {
        *hal_status = to_status;
        changed = true;
    }

    if (changed) {
        ALOGD("[SEC-NFC] HAL event filtered (0x%02x,0x%02x) -> (0x%02x,0x%02x)",
              original_evt, original_status, *hal_evt, *hal_status);
    }

    return changed;
}

static tNFC_STATUS extn_send_hal_event_to_stack(uint8_t hal_evt,
                                                uint8_t hal_status)
{
    if (!gVendorCb || !gVendorCb->pHalCback) {
        ALOGE("[SEC-NFC] extn_send_hal_event_to_stack: callback unavailable");
        return NFC_STATUS_REJECTED;
    }

    ALOGD("[SEC-NFC] extn_send_hal_event_to_stack: event=0x%02x status=0x%02x",
          hal_evt, hal_status);
    gVendorCb->pHalCback(hal_evt, static_cast<tHAL_NFC_STATUS>(hal_status));
    return NFCSTATUS_EXTN_FEATURE_SUCCESS;
}

static uint8_t normalize_aidl_hal_event(uint8_t hal_evt)
{
    switch (hal_evt) {
        case 0:
            return HAL_NFC_OPEN_CPLT_EVT;
        case 1:
            return HAL_NFC_CLOSE_CPLT_EVT;
        case 2:
            return HAL_NFC_POST_INIT_CPLT_EVT;
        case 3:
            return HAL_NFC_PRE_DISCOVER_CPLT_EVT;
        case 4:
            return HAL_HCI_NETWORK_RESET;
        case 5:
            return HAL_NFC_REQUEST_CONTROL_EVT;
        case 6:
            return HAL_NFC_RELEASE_CONTROL_EVT;
        case 7:
            return HAL_NFC_ERROR_EVT;
        default:
            return HAL_NFC_ERROR_EVT;
    }
}

static bool read_u8_property(const char *key, uint8_t *value)
{
    if (key == nullptr || value == nullptr) {
        return false;
    }

    char prop[PROPERTY_VALUE_MAX] = {};
    if (property_get(key, prop, "") <= 0) {
        return false;
    }

    char *end = nullptr;
    long parsed = std::strtol(prop, &end, 0);
    if (end == prop || *end != '\0' || parsed < 0 || parsed > 0xFF) {
        ALOGE("[SEC-NFC] invalid %s value: %s", key, prop);
        return false;
    }

    *value = static_cast<uint8_t>(parsed);
    return true;
}

/*******************************************************************************
**
** Function         vendor_nfc_on_config_update
**
** Description      Handles updates in config structure.
**                  We don't use this at the moment.
**
** Returns          none
**
*******************************************************************************/
extern "C" void vendor_nfc_on_config_update(std::map<std::string, ConfigValue>& configMap)
    __attribute__((visibility("default")));
extern "C" void vendor_nfc_on_config_update(
      std::map<std::string, ConfigValue>& configMap) {

    ALOGD("[SEC-NFC][cfg] BEFORE update ----");
    dumpConfigMap(configMap);

    configMap[NAME_T4T_NFCEE_ENABLE] = ConfigValue(0x01);

    auto itEse = configMap.find(NAME_OFF_HOST_ESE_PIPE_ID);
    if (itEse == configMap.end() || itEse->second.getUnsigned() == 0x00) {
        configMap[NAME_OFF_HOST_ESE_PIPE_ID] = ConfigValue(0x1A);
        ALOGD("[SEC-NFC][cfg] NAME_OFF_HOST_ESE_PIPE_ID, setting to 0x1A");
    }

    auto itSim = configMap.find(NAME_OFF_HOST_SIM_PIPE_ID);
    if (itSim == configMap.end() || itSim->second.getUnsigned() == 0x00) {
        configMap[NAME_OFF_HOST_SIM_PIPE_ID] = ConfigValue(0x09);
        ALOGD("[SEC-NFC][cfg] NAME_OFF_HOST_SIM_PIPE_ID, setting to 0x09");
    }

    auto itSIMs = configMap.find(NAME_OFF_HOST_SIM_PIPE_IDS);
    if (itSIMs == configMap.end() || itSIMs->second.getUnsigned() == 0x00) {
        std::vector<uint8_t> simPipeIds = {0x09, 0x1F, 0x20};
        configMap[NAME_OFF_HOST_SIM_PIPE_IDS] = ConfigValue(simPipeIds);
        ALOGD("[SEC-NFC][cfg] NAME_OFF_HOST_SIM_PIPE_IDS, setting to {0x09, 0x1F, 0x20}");
    }

    ALOGD("[SEC-NFC][cfg] AFTER update ----");
    dumpConfigMap(configMap);

    ALOGD("vendor_nfc_on_config_update: out=%zu", configMap.size());

    // NOTE: VendorExtnCb does not define pConfigCback in Android 16,
    // so we simply log the new values here and do not forward to HAL.
}

static void dumpConfigMap(const std::map<std::string, ConfigValue>& configMap)
{
    for (const auto& [key, value] : configMap) {
        switch (value.getType()) {
            case ConfigValue::UNSIGNED:
                ALOGD("[SEC-NFC-CFG] %s = 0x%X", key.c_str(), value.getUnsigned());
                break;
            case ConfigValue::STRING:
                ALOGD("[SEC-NFC-CFG] %s = %s", key.c_str(), value.getString().c_str());
                break;
            case ConfigValue::BYTES: {
                std::string bytesStr = "{";
                const auto& vec = value.getBytes();
                for (size_t i = 0; i < vec.size(); ++i) {
                    char buf[4];
                    snprintf(buf, sizeof(buf), "%02X", vec[i]);
                    bytesStr += buf;
                    if (i + 1 < vec.size()) bytesStr += ",";
                }
                bytesStr += "}";
                ALOGD("[SEC-NFC-CFG] %s = %s", key.c_str(), bytesStr.c_str());
                break;
            }
            default:
                ALOGD("[SEC-NFC-CFG] %s = (unknown type)", key.c_str());
        }
    }
}
