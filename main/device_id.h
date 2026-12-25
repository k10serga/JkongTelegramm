#pragma once
/*
 * ID платы из заводского MAC (eFuse): SPS-XXXXXXXXXXXX. Из него же — имя точки доступа.
 * Форматирование не зависит от ESP-IDF и проверяется хост-тестами.
 */
#include <stddef.h>
#include <stdint.h>

#define DEVICE_ID_LEN 17    // "SPS-" + 12 HEX + '\0'

void device_id_format(const uint8_t mac[6], char out[DEVICE_ID_LEN]);
// "SPS-Setup-XXXX" — два последних байта MAC; не длиннее cap (с учётом '\0')
void device_ap_ssid_format(const uint8_t mac[6], char *out, size_t cap);

void        device_id_init(void);       // читает MAC один раз; вызывать до control_start() и net_start()
const char *device_id(void);
const char *device_ap_ssid(void);
