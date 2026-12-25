#include <stdlib.h>
#include <time.h>
#include "nvs_flash.h"
#include "esp_log.h"
#include "esp_partition.h"
#include "config.h"
#include "settings.h"
#include "energy.h"
#include "control.h"
#include "telegram.h"
#include "net.h"
#include "web.h"
#include "ota.h"
#include "diag.h"
#include "device_id.h"

// После OTA с 1.x таблица разделов остаётся старой. Прошивка с ней работает, просто сообщаем в лог.
static void check_partition_table(void)
{
    if (!esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, "storage"))
        ESP_LOGW("main", "старая разметка флеша (нет раздела storage): нужно один раз обновить плату по USB");
}

void app_main(void)
{
    diag_init();        // лог в RTC-память и причина прошлой перезагрузки — первым делом
    check_partition_table();
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);

    setenv("TZ", TIMEZONE, 1);
    tzset();

    settings_init();    // настройки из NVS (или по умолчанию)
    energy_init();      // профиль потребления
    device_id_init();   // ID платы и имя точки доступа — до control_start и net_start
    tg_init();          // очередь сообщений нужна до запуска управления
    ota_init();         // состояние прошивки после обновления / отката
    control_start();    // реле в OFF, опрос BMS
    net_start();        // Wi-Fi, точка доступа при необходимости, SNTP
    web_start();        // страница настроек
    tg_start();         // бот
}
