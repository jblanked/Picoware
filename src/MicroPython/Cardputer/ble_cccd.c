// MicroPython accepts CCCD writes without storing them. On unsubscribe,
// ESP-NimBLE forwards the missing-record status (5) as ATT authentication
// failure, prompting BlueZ to pair again and discard a working bond.
// Only make this specific descriptor removal idempotent. Peer key deletion
// and the generic store iterator must still see BLE_HS_ENOENT.
#include "host/ble_hs.h"
#include "host/ble_store.h"

int __real_ble_store_delete_cccd(const struct ble_store_key_cccd *key);

int __wrap_ble_store_delete_cccd(const struct ble_store_key_cccd *key) {
    int rc = __real_ble_store_delete_cccd(key);
    return rc == BLE_HS_ENOENT ? 0 : rc;
}
