/*
 *   Copyright (C) 2021 SAMSUNG Convergence NFC
 *
 *   Licensed under the Samsung proprietary License(the "License")
 *   Author: Wonchurl Jang <wc7.jang@samsung.com>
 *
 */

#define NFC_PROPERTY_BUILD_TYPE            "ro.build.type"                 // build_type
#define NFC_PROPERTY_PRODUCT_NAME          "ro.product.name"               // product_name
#define NFC_PROPERTY_CSC_SALES_CODE        "ro.csc.sales_code"             // csc_sales_code
#define NFC_PROPERTY_OMC_SALES_CODE        "persist.omc.sales_code"        // omc_sales_code
#define NFC_PROPERTY_CSC_COUNTRY_CODE      "ro.csc.country_code"           // csc_country_code

#define NFC_PROPERTY_SHIP_BINARY           "ro.product_ship"               // ship_binary
#define NFC_PROPERTY_FIRST_API_LEVEL       "ro.product.first_api_level"    // first_api_level
#define NFC_PROPERTY_HARDWARE_SKU          "ro.boot.hardware.sku"          // hardware_sku
#define NFC_PROPERTY_HARDWARE_MST          "ro.boot.hardware.mst"          // hardware mst
#define NFC_PROPERTY_DEBUG_LEVEL           "ro.debug_level"                // debug_level

#define NFC_PROPERTY_SYSTEM_ROOT_IMAGE     "ro.build.system_root_image"    // system_root_image
#define NFC_PROPERTY_REVISION              "ro.revision"                   // revision
#define NFC_PROPERTY_FACTORY_BINARY        "ro.factory.factory_binary"     // factory_binary
#define NFC_PROPERTY_SETUPWIZARD_STATE     "persist.sys.setupwizard"       // setupwizard_state
#define NFC_PROPERTY_SIM_STATE             "gsm.sim.state"                 // sim_state

#define NFC_PROPERTY_SEM_DAEMON_READY      "security.semdaemonfinish"            // sem_daemon_ready
#define NFC_PROPERTY_SENT_SCRS_EVENT       "nfc.sent_scrs_event"                 // sent_scrs_event
#define NFC_PROPERTY_RADIO_SHUTDOWN        "sys.radio.shutdown"                  // radio_shutdown
#define NFC_PROPERTY_SECURE_EVENT_TYPE     "persist.nfc.secure_event_type"       // secure_event_type
#define NFC_PROPERTY_ACCESS_CONTROL_TYPE   "persist.nfc.access_control_type"     // access_control_type

#define NFC_PROPERTY_ARMY_TEST_MODE        "persist.nfc.test.army"         // army_test_mode
#define NFC_PROPERTY_REMOTE_LOCK           "persist.nfc.remotelock"        // remote_lock
#define NFC_PROPERTY_COVER_FOTA_MODE       "nfc.cover.fota_mode"           // cover_fota_mode
#define NFC_PROPERTY_COVER_STATE           "nfc.cover.state"               // cover_state
#define NFC_PROPERTY_COVER_ID              "nfc.cover.cover_id"            // cover_id

#define NFC_PROPERTY_FORCE_FW_DOWNLOAD     "nfc.fw.force_download"         // force_fw_download
#define NFC_PROPERTY_FW_DOWNLOAD_COMPLETED "persist.nfc.fw.download_complete"    // fw_download_completed
#define NFC_PROPERTY_ROBOT_TEST_MODE       "nfc.log.robot_test"            // robot_test_mode
#define NFC_PROPERTY_PREFERRED_WALLET      "nfc.preferred.wallet"          // preferred_wallet
#define NFC_PROPERTY_DISABLE_RF            "persist.nfc.disable_rf"        // disable_rf

#define NFC_PROPERTY_RF_FLAG               "persist.nfc.test.rf_flag"      // rf_flag
#define NFC_PROPERTY_INITIALIZED           "nfc.initialized"               // initialized
#define NFC_PROPERTY_LOG_INDEX             "persist.nfc.log.index"         // log_index
#define NFC_PROPERTY_BOOT_DELAY            "nfc.boot_delay"                // boot_delay
#define NFC_PROPERTY_BOOT_REASON           "nfc.boot_reason"               // boot_reason

#define NFC_PROPERTY_RECOVERY_SE           "nfc.recovery_se"               // recovery_se
#define NFC_PROPERTY_SPAY_TRANSIT_CARD     "persist.spay.transitcard"      // spay_transit_card
#define NFC_PROPERTY_SUPPORT_SIM1          "nfc.product.support.uicc"      // support_sim1
#define NFC_PROPERTY_SUPPORT_SIM2          "nfc.product.support.uicc2"     // support_sim2
#define NFC_PROPERTY_SUPPORT_ESE1          "nfc.product.support.ese"       // support_ese1
#define NFC_PROPERTY_SUPPORT_T4TE          "nfc.product.support.t4te"       // support_t4temul
#define NFC_PROPERTY_SUPPORT_ESIM          "nfc.product.support.esim"       // support_esim
#define NFC_PROPERTY_SUPPORT_EUICC         "nfc.product.support.euicc"      // support_esim

#define NFC_PROPERTY_SUPPORT_NONAID               "nfc.product.support.nonaid"    // support_nonaid
#define NFC_PROPERTY_DYNAMIC_FW_LOADING           "nfc.fw.dfl"                    // dynamic_fw_loading
#define NFC_PROPERTY_DYNAMIC_FW_LOADING_OVERRIDE  "nfc.fw.dfl_ovrd"        // dynamic_fw_loading_override
#define NFC_PROPERTY_FW_VERSION                   "nfc.fw.ver"                    // fw_version
#define NFC_PROPERTY_RF_REG_DISPLAY_VERSION       "nfc.fw.rfreg_display_ver"      // rf_reg_display_version

#define NFC_PROPERTY_RF_REG_VERSION        "nfc.fw.rfreg_ver"              // rf_reg_version
#define NFC_PROPERTY_SW_REG_DISPLAY_VERSION  "nfc.fw.swreg_display_ver"    // sw_reg_display_version
#define NFC_PROPERTY_SW_REG_VERSION        "nfc.fw.swreg_ver"              // sw_reg_version
#define NFC_PROPERTY_DEBUG_ENABLED         "nfc.debug_enabled"               // debug_enabled

#define DEBUG_LEVEL_PROP_LOW               "0x4f4c"
#define DEBUG_LEVEL_PROP_MID               "0x494d"
#define DEBUG_LEVEL_PROP_HIGH              "0x4948"
