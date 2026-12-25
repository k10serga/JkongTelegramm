#include "device_id.h"
#include <stdio.h>
#include <string.h>
#include "config.h"
#ifdef ESP_PLATFORM
#include "esp_log.h"
#include "esp_mac.h"
#endif

static char s_id[DEVICE_ID_LEN];
static char s_ap_ssid[33];      // SSID — до 32 символов

void device_id_format(const uint8_t mac[6], char out[DEVICE_ID_LEN])
{
    snprintf(out, DEVICE_ID_LEN, "SPS-%02X%02X%02X%02X%02X%02X",
             mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
}

void device_ap_ssid_format(const uint8_t mac[6], char *out, size_t cap)
{
    snprintf(out, cap, "%s%02X%02X", SETUP_AP_PREFIX, mac[4], mac[5]);
}

// Не прочитался (или сборка на ПК) -> нулевой MAC: плата должна работать и так
static void read_mac(uint8_t mac[6])
{
#ifdef ESP_PLATFORM
    const esp_err_t err = esp_efuse_mac_get_default(mac);
    if (err == ESP_OK) return;
    ESP_LOGE("device_id", "не удалось прочитать MAC из eFuse: %s", esp_err_to_name(err));
#endif
    memset(mac, 0, 6);
}

void device_id_init(void)
{
    uint8_t mac[6];
    read_mac(mac);
    device_id_format(mac, s_id);
    device_ap_ssid_format(mac, s_ap_ssid, sizeof(s_ap_ssid));
}

const char *device_id(void) { return s_id; }
const char *device_ap_ssid(void) { return s_ap_ssid; }
