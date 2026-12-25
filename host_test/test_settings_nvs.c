// settings.c целиком поверх NVS в памяти: порядок загрузки ключей, сохранение, отказы флеша
#include "unity.h"
#include <stdbool.h>
#include <string.h>
#include "nvs.h"
#include "settings.h"

// ------------------------------------------------------------------ NVS в памяти

typedef struct { char key[16]; uint8_t data[1200]; size_t size; bool used; } slot_t;
static slot_t    slots[4];
static bool      ns_exists;
static esp_err_t read_err;       // ошибка чтения ключа "v2"
static esp_err_t write_err;
static int       writes;

static slot_t *slot(const char *key, bool create)
{
    for (int i = 0; i < 4; i++) if (slots[i].used && !strcmp(slots[i].key, key)) return &slots[i];
    for (int i = 0; create && i < 4; i++) {
        if (slots[i].used) continue;
        slots[i].used = true;
        strcpy(slots[i].key, key);
        return &slots[i];
    }
    return NULL;
}

static void put(const char *key, const void *data, size_t size)
{
    slot_t *k = slot(key, true);
    TEST_ASSERT_NOT_NULL(k);
    memcpy(k->data, data, size);
    k->size = size;
    ns_exists = true;
}

const char *esp_err_to_name(esp_err_t err) { (void)err; return "err"; }

esp_err_t nvs_open(const char *ns, nvs_open_mode_t mode, nvs_handle_t *out)
{
    TEST_ASSERT_EQUAL_STRING("settings", ns);
    if (mode == NVS_READWRITE) ns_exists = true;
    if (!ns_exists) return ESP_ERR_NVS_NOT_FOUND;
    *out = 1;
    return ESP_OK;
}

esp_err_t nvs_get_blob(nvs_handle_t h, const char *key, void *out, size_t *size)
{
    (void)h;
    if (read_err != ESP_OK && !strcmp(key, "v2")) return read_err;
    const slot_t *k = slot(key, false);
    if (!k) return ESP_ERR_NVS_NOT_FOUND;
    if (out) {
        if (*size < k->size) return ESP_ERR_NVS_INVALID_LENGTH;
        memcpy(out, k->data, k->size);
    }
    *size = k->size;
    return ESP_OK;
}

esp_err_t nvs_set_blob(nvs_handle_t h, const char *key, const void *value, size_t size)
{
    (void)h;
    if (write_err != ESP_OK) return write_err;
    writes++;
    put(key, value, size);
    return ESP_OK;
}

esp_err_t nvs_commit(nvs_handle_t h) { (void)h; return ESP_OK; }
void nvs_close(nvs_handle_t h) { (void)h; }

// ------------------------------------------------------------------ тесты

static settings_v1_t v1;

static void fresh(void)
{
    memset(slots, 0, sizeof(slots));
    ns_exists = false;
    read_err = write_err = ESP_OK;
    writes = 0;
}

// Плата с настройками от 1.4.2
static void fresh_with_v1(void)
{
    fresh();
    memset(&v1, 0, sizeof(v1));
    v1.magic = SET_MAGIC;
    v1.version = 1;
    strcpy(v1.device_name, "Дача");
    strcpy(v1.wifi_ssid, "home");
    strcpy(v1.wifi_pass, "12345678");
    strcpy(v1.tg_token, "1:AA");
    v1.chat_ids[0] = 111;
    strcpy(v1.web_pass, "pass1234");
    v1.cells = 14;
    v1.cell_off_mv = 4050;
    v1.cell_on_mv = 3900;
    v1.cell_force_on_mv = 3600;
    v1.cell_force_off_mv = 3700;
    v1.grid_lost_a = 1.0f;
    v1.grid_back_a = 0.5f;
    v1.current_sign = -1;
    put("v1", &v1, sizeof(v1));
}

static void assert_v1_untouched(void)
{
    const slot_t *k = slot("v1", false);
    TEST_ASSERT_NOT_NULL(k);
    TEST_ASSERT_EQUAL(sizeof(v1), k->size);
    TEST_ASSERT_EQUAL_MEMORY(&v1, k->data, sizeof(v1));
}

static void test_upgrade_migrates_once(void)
{
    fresh_with_v1();
    settings_init();
    TEST_ASSERT_EQUAL_STRING("home", settings()->wifi_ssid);
    TEST_ASSERT_EQUAL_STRING("1:AA", settings()->tg_token);
    TEST_ASSERT_EQUAL(14, settings()->cells);
    TEST_ASSERT_EQUAL(1, writes);
    TEST_ASSERT_NOT_NULL(slot("v2", false));
    assert_v1_untouched();

    settings_init();                    // следующая загрузка: уже v2, повторной записи нет
    TEST_ASSERT_EQUAL_STRING("home", settings()->wifi_ssid);
    TEST_ASSERT_EQUAL(1, writes);
}

static void test_v2_wins_over_v1(void)
{
    fresh_with_v1();
    settings_init();
    settings_t n = *settings();
    strcpy(n.wifi_ssid, "new-net");
    n.cells = 50;
    TEST_ASSERT_EQUAL(ESP_OK, settings_save(&n));
    settings_init();
    TEST_ASSERT_EQUAL_STRING("new-net", settings()->wifi_ssid);
    TEST_ASSERT_EQUAL(50, settings()->cells);
    assert_v1_untouched();
}

// Сброс порогов со страницы: старые пороги из "v1" после перезагрузки не возвращаются
static void test_reset_does_not_resurrect_v1(void)
{
    fresh_with_v1();
    settings_init();
    settings_t n = *settings();
    settings_defaults(&n, true);
    TEST_ASSERT_EQUAL(ESP_OK, settings_save(&n));
    settings_init();
    TEST_ASSERT_EQUAL(13, settings()->cells);
    TEST_ASSERT_EQUAL_STRING("home", settings()->wifi_ssid);
}

static void test_corrupt_v2_falls_back_to_v1(void)
{
    fresh_with_v1();
    settings_init();
    slot("v2", false)->size -= 4;
    settings_init();
    TEST_ASSERT_EQUAL_STRING("home", settings()->wifi_ssid);
    TEST_ASSERT_EQUAL(2, writes);
    TEST_ASSERT_EQUAL(sizeof(settings_t), slot("v2", false)->size);
}

static void test_oversized_v2_ignored(void)
{
    fresh_with_v1();
    static const uint8_t big[1100];
    put("v2", big, sizeof(big));
    settings_init();
    TEST_ASSERT_EQUAL_STRING("home", settings()->wifi_ssid);
    TEST_ASSERT_EQUAL(sizeof(settings_t), slot("v2", false)->size);
}

static void test_save_failure_keeps_migrated_in_ram(void)
{
    fresh_with_v1();
    write_err = ESP_ERR_NVS_NOT_ENOUGH_SPACE;
    settings_init();
    TEST_ASSERT_EQUAL_STRING("home", settings()->wifi_ssid);
    TEST_ASSERT_EQUAL_STRING("1:AA", settings()->tg_token);
    TEST_ASSERT_TRUE(settings_chat_allowed(111));
    TEST_ASSERT_EQUAL(14, settings()->cells);
    TEST_ASSERT_NULL(slot("v2", false));
    assert_v1_untouched();
}

static void test_invalid_v1_keeps_network_without_write(void)
{
    fresh_with_v1();
    v1.cells = 0;
    put("v1", &v1, sizeof(v1));
    settings_init();
    TEST_ASSERT_EQUAL_STRING("home", settings()->wifi_ssid);
    TEST_ASSERT_EQUAL(13, settings()->cells);
    TEST_ASSERT_EQUAL(0, writes);
    assert_v1_untouched();
}

static void test_invalid_v2_keeps_network_without_write(void)
{
    fresh_with_v1();
    settings_init();
    settings_t bad = *settings();
    strcpy(bad.wifi_ssid, "v2-net");
    bad.cell_on_mv = 5000;
    put("v2", &bad, sizeof(bad));
    writes = 0;
    settings_init();
    TEST_ASSERT_EQUAL_STRING("v2-net", settings()->wifi_ssid);
    TEST_ASSERT_EQUAL(3900, settings()->cell_on_mv);
    TEST_ASSERT_EQUAL(0, writes);
}

static void test_first_boot_saves_defaults(void)
{
    fresh();
    settings_init();
    TEST_ASSERT_EQUAL_STRING("stub-ssid", settings()->wifi_ssid);
    TEST_ASSERT_EQUAL(1, writes);
    TEST_ASSERT_NULL(slot("v1", false));
    TEST_ASSERT_NOT_NULL(slot("v2", false));
}

// Ключ есть, но не прочитался: перезаписывать его нельзя — при следующей загрузке может прочитаться
static void test_read_error_does_not_overwrite_v2(void)
{
    fresh_with_v1();
    settings_init();
    settings_t n = *settings();
    strcpy(n.wifi_ssid, "new-net");
    settings_save(&n);
    writes = 0;
    read_err = ESP_FAIL;
    settings_init();
    TEST_ASSERT_EQUAL_STRING("home", settings()->wifi_ssid);
    TEST_ASSERT_EQUAL(0, writes);
    read_err = ESP_OK;
    settings_init();
    TEST_ASSERT_EQUAL_STRING("new-net", settings()->wifi_ssid);
}

void run_settings_nvs_tests(void)
{
    RUN_TEST(test_upgrade_migrates_once);
    RUN_TEST(test_v2_wins_over_v1);
    RUN_TEST(test_reset_does_not_resurrect_v1);
    RUN_TEST(test_corrupt_v2_falls_back_to_v1);
    RUN_TEST(test_oversized_v2_ignored);
    RUN_TEST(test_save_failure_keeps_migrated_in_ram);
    RUN_TEST(test_invalid_v1_keeps_network_without_write);
    RUN_TEST(test_invalid_v2_keeps_network_without_write);
    RUN_TEST(test_first_boot_saves_defaults);
    RUN_TEST(test_read_error_does_not_overwrite_v2);
}
