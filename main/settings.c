#include "settings.h"
#include <stdlib.h>
#include "esp_log.h"
#include "nvs.h"

static const char *TAG = "settings";

#define NVS_NS       "settings"
#define NVS_KEY      "v2"
#define NVS_KEY_1X   "v1"         // настройки прошивок 1.x: только чтение, нужны им при откате
#define BLOB_MAX     1024

static settings_t s_set;

const settings_t *settings(void) { return &s_set; }

bool settings_chat_allowed(int64_t id)
{
    if (id == 0) return false;
    for (int i = 0; i < SET_MAX_CHATS; i++) {
        if (s_set.chat_ids[i] == id) return true;
    }
    return false;
}

esp_err_t settings_save(const settings_t *s)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open(NVS_NS, NVS_READWRITE, &h);
    if (err != ESP_OK) return err;
    err = nvs_set_blob(h, NVS_KEY, s, sizeof(*s));
    if (err == ESP_OK) err = nvs_commit(h);
    nvs_close(h);
    return err;
}

// Прочитать ключ и разобрать. ESP_OK — ключ прочитан (подошёл ли он — в *res), ESP_ERR_NVS_NOT_FOUND — ключа нет.
static esp_err_t load_key(nvs_handle_t h, const char *key, settings_t *out, set_load_t *res)
{
    *res = SET_LOAD_DEFAULTS;
    size_t size = 0;
    esp_err_t err = nvs_get_blob(h, key, NULL, &size);
    if (err != ESP_OK) return err;
    if (size == 0 || size > BLOB_MAX) return ESP_OK;    // точно не настройки
    void *blob = malloc(size);
    if (!blob) return ESP_ERR_NO_MEM;
    err = nvs_get_blob(h, key, blob, &size);
    if (err == ESP_OK) *res = settings_from_blob(blob, size, out);
    free(blob);
    return err;
}

// "v2" -> "v1" с переносом -> значения по умолчанию.
// *may_save = false, если какой-то ключ есть, но не прочитался: перезапись стёрла бы его окончательно.
static set_load_t load(settings_t *out, bool *may_save)
{
    set_load_t res = SET_LOAD_DEFAULTS;
    nvs_handle_t h;
    esp_err_t err = nvs_open(NVS_NS, NVS_READONLY, &h);
    *may_save = err == ESP_OK || err == ESP_ERR_NVS_NOT_FOUND;
    if (err == ESP_OK) {
        static const char *const keys[] = { NVS_KEY, NVS_KEY_1X };
        for (int i = 0; i < 2 && res == SET_LOAD_DEFAULTS; i++) {
            err = load_key(h, keys[i], out, &res);
            if (err == ESP_OK && res == SET_LOAD_DEFAULTS) {
                ESP_LOGW(TAG, "ключ \"%s\" не распознан", keys[i]);
            } else if (err != ESP_OK && err != ESP_ERR_NVS_NOT_FOUND) {
                ESP_LOGE(TAG, "ключ \"%s\" не прочитан: %s", keys[i], esp_err_to_name(err));
                *may_save = false;
            }
        }
        nvs_close(h);
    }
    if (res == SET_LOAD_DEFAULTS) settings_defaults(out, false);
    return res;
}

void settings_init(void)
{
    bool may_save;
    const set_load_t res = load(&s_set, &may_save);
    if (res == SET_LOAD_DEFAULTS) ESP_LOGW(TAG, "настроек нет, беру значения по умолчанию");

    const char *bad = settings_validate(&s_set);
    if (bad && res != SET_LOAD_DEFAULTS) {
        // Только в памяти: во флеше остаётся то, что было
        ESP_LOGW(TAG, "настройки некорректны (%s), пороги сброшены", bad);
        settings_defaults(&s_set, true);
    } else if (res != SET_LOAD_OK && may_save) {
        const esp_err_t err = settings_save(&s_set);
        if (err != ESP_OK)                 ESP_LOGE(TAG, "настройки не записаны: %s", esp_err_to_name(err));
        else if (res == SET_LOAD_MIGRATED) ESP_LOGI(TAG, "налаштування перенесено з 1.x");
    }
    ESP_LOGI(TAG, "%s: %uS%uP, выкл %.2f В/яч, вкл %.2f В/яч, резерв %u ч, Wi-Fi \"%s\"",
             s_set.device_name, s_set.cells, s_set.parallel, s_set.cell_off_mv / 1000.0f, s_set.cell_on_mv / 1000.0f,
             s_set.reserve_h, s_set.wifi_ssid);
}
