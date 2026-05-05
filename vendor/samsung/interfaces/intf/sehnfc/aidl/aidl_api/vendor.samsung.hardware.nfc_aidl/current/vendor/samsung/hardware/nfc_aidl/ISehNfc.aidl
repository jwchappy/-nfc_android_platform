/*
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

package vendor.samsung.hardware.nfc_aidl;

/**
 * ISehNfc is the vendor-specific NFC interface.
 * ISehNfc manages the special features such as NPT Mode, Persist Log and so on.
 */
@VintfStability
interface ISehNfc {
    // Adding return type to method instead of out param String value since there is only one return value.
    /**
     * sehGetProperty() is called to get the value matching the key for vendor specific properties
     *
     * @param key the string value to get the vendor specific property value matching this key
     * @return the string value if finding the matched key in vendor specific properties
     * and the empty value of string if don't find the matched key
     */
    String sehGetProperty(in String key);

    // Adding return type to method instead of out param boolean isPrintable since there is only one return value.
    /**
     * sehIsDriverPinStatusPrintable() is called for checking
     * to be able to print the status log of NFC Controller device
     *
     * @return true if the device is able to print the status log of NFC Controller device
     */
    boolean sehIsDriverPinStatusPrintable();

    // Adding return type to method instead of out param boolean isSupport since there is only one return value.
    /**
     * sehIsNptModeSupported() is called for checking to suppport the NPT Mode
     *
     * The NPT Mode is the abbreviation for NFC Power Transmission Mode
     * where it is able to send Commands and receive Responses even though the status of NFC is off
     *
     * @return true if the device supports NPT Mode
     */
    boolean sehIsNptModeSupported();

    // Adding return type to method instead of out param String result since there is only one return value.
    /**
     * sehLoadPersistLog() is called to load the persist log of NFC in file pointed by index
     *
     * @param index that which file is used to save the persist log
     * @return the log mabe by the string format saved in file pointed by index
     */
    String sehLoadPersistLog(in byte index);

    // Adding return type to method instead of out param boolean isPrintable since there is only one return value.
    /**
     * sehPrintDriverPinStatus() is called for printing the status log of NFC Controller device
     *
     * This API should be called after calling the sehIsDriverPinStatusPrintable()
     * to check whether the device is able to print the status log of NFC Controller device or not.
     *
     * @return true if the device is able to print the status log of NFC Controller device
     */
    boolean sehPrintDriverPinStatus();

    // Adding return type to method instead of out param boolean result since there is only one return value.
    /**
     * sehResetEse() is called to reset the eSE
     * if calling the sehResetEse(), the device should disable the power of eSE and re-enable the power of eSE
     *
     * @return true if device reset the eSE successfully
     */
    boolean sehResetEse();

    // Adding return type to method instead of out param byte index since there is only one return value.
    /**
     * sehSavePersistLog() is called to save the persist log of NFC with the reason
     * that why save the log at that time when saving the dump log
     *
     * @param reason the reason why saved the persist log at this time
     * @return the number within 0 to 4 that means which file index save the log
     */
    byte sehSavePersistLog(in byte reason);

    // Adding return type to method instead of out param boolean isSupport since there is only one return value.
    /**
     * sehSetNptModeEnabled() is called for enabling / disabling the NPT Mode
     *
     * This API should be called after calling the sehIsNptModeSupported()
     * to check whether the device supports NPT Mode or not.
     *
     * @param enabled true if it want to enable the NPT Mode and false if it want to disable the NPT Mode
     * @return true if the device supports NPT Mode
     */
    boolean sehSetNptModeEnabled(in boolean enabled);

    // Adding return type to method instead of out param boolean result since there is only one return value.
    /**
     * sehSetProperty() is called to set the value matching the key for vendor specific properties
     *
     * @param key the string value to set the vendor specific property value matching this key
     * @param value the string value wanting to set in the vendor specific property
     * @return true if it set the value successfully
     */
    boolean sehSetProperty(in String key, in String value);
}
