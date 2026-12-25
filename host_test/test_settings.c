#include "unity.h"
#include <math.h>
#include <stddef.h>
#include <string.h>
#include "config.h"
#include "settings_logic.h"

static settings_t s;

static void defaults(void)
{
    memset(&s, 0, sizeof(s));
    settings_defaults(&s, false);
}

// Настройки 1.4.2: все поля отличаются и от нуля, и от значений по умолчанию
static settings_v1_t sample_v1(void)
{
    settings_v1_t v1;
    memset(&v1, 0xA5, sizeof(v1));     // мусор в выравнивании не должен попасть в новые поля
    v1.magic = SET_MAGIC;
    v1.version = 1;
    strcpy(v1.device_name, "Дача");
    strcpy(v1.wifi_ssid, "home");
    strcpy(v1.wifi_pass, "12345678");
    strcpy(v1.tg_token, "1:AA");
    memset(v1.chat_ids, 0, sizeof(v1.chat_ids));
    v1.chat_ids[0] = 111;
    v1.chat_ids[1] = -222;
    v1.chat_ids[3] = -1001234567890LL;
    strcpy(v1.web_pass, "pass1234");
    v1.cells = 14;
    v1.capacity_ah = 280;
    v1.min_soc = 20;
    v1.cell_off_mv = 4060;
    v1.cell_on_mv = 3910;
    v1.cell_force_on_mv = 3610;
    v1.cell_force_off_mv = 3710;
    v1.night_start = 22;
    v1.night_end = 6;
    v1.reserve_h = 5;
    v1.reserve_hyst_pct = 25;
    v1.default_load_w = 450;
    v1.grid_lost_a = 2.5f;
    v1.grid_back_a = 1.5f;
    v1.current_sign = -1;
    return v1;
}

static void test_migrate_v1_keeps_everything(void)
{
    const settings_v1_t v1 = sample_v1();
    memset(&s, 0xFF, sizeof(s));
    TEST_ASSERT_EQUAL(SET_LOAD_MIGRATED, settings_from_blob(&v1, sizeof(v1), &s));
    TEST_ASSERT_EQUAL_HEX32(SET_MAGIC, s.magic);
    TEST_ASSERT_EQUAL(2, s.version);
    TEST_ASSERT_EQUAL_STRING("Дача", s.device_name);
    TEST_ASSERT_EQUAL_STRING("home", s.wifi_ssid);
    TEST_ASSERT_EQUAL_STRING("12345678", s.wifi_pass);
    TEST_ASSERT_EQUAL_STRING("1:AA", s.tg_token);
    TEST_ASSERT_TRUE(s.chat_ids[0] == 111);
    TEST_ASSERT_TRUE(s.chat_ids[1] == -222);
    TEST_ASSERT_TRUE(s.chat_ids[2] == 0);
    TEST_ASSERT_TRUE(s.chat_ids[3] == -1001234567890LL);
    TEST_ASSERT_EQUAL_STRING("pass1234", s.web_pass);
    TEST_ASSERT_EQUAL(14, s.cells);
    TEST_ASSERT_EQUAL(280, s.capacity_ah);
    TEST_ASSERT_EQUAL(20, s.min_soc);
    TEST_ASSERT_EQUAL(4060, s.cell_off_mv);
    TEST_ASSERT_EQUAL(3910, s.cell_on_mv);
    TEST_ASSERT_EQUAL(3610, s.cell_force_on_mv);
    TEST_ASSERT_EQUAL(3710, s.cell_force_off_mv);
    TEST_ASSERT_EQUAL(22, s.night_start);
    TEST_ASSERT_EQUAL(6, s.night_end);
    TEST_ASSERT_EQUAL(5, s.reserve_h);
    TEST_ASSERT_EQUAL(25, s.reserve_hyst_pct);
    TEST_ASSERT_EQUAL(450, s.default_load_w);
    TEST_ASSERT_TRUE(s.grid_lost_a == 2.5f);
    TEST_ASSERT_TRUE(s.grid_back_a == 1.5f);
    TEST_ASSERT_EQUAL(-1, s.current_sign);
    TEST_ASSERT_EQUAL(1, s.parallel);
    TEST_ASSERT_EQUAL(3700, s.cell_nominal_mv);
    TEST_ASSERT_NULL(settings_validate(&s));
}

// Буфер из NVS может быть не выровнен под int64_t
static void test_migrate_unaligned_blob(void)
{
    const settings_v1_t v1 = sample_v1();
    static uint8_t buf[sizeof(settings_v1_t) + 1];
    memcpy(buf + 1, &v1, sizeof(v1));
    TEST_ASSERT_EQUAL(SET_LOAD_MIGRATED, settings_from_blob(buf + 1, sizeof(v1), &s));
    TEST_ASSERT_EQUAL_STRING("home", s.wifi_ssid);
    TEST_ASSERT_TRUE(s.chat_ids[1] == -222);
}

static settings_t sample_v2(void)
{
    settings_t v2;
    memset(&v2, 0, sizeof(v2));
    settings_defaults(&v2, false);
    strcpy(v2.wifi_ssid, "home2");
    v2.cells = 50;
    v2.parallel = 4;
    v2.cell_nominal_mv = 3200;
    return v2;
}

static void test_load_v2_as_is(void)
{
    const settings_t v2 = sample_v2();
    TEST_ASSERT_EQUAL(SET_LOAD_OK, settings_from_blob(&v2, sizeof(v2), &s));
    TEST_ASSERT_EQUAL_MEMORY(&v2, &s, sizeof(s));
}

// Новые поля поместились в хвост v1: размеры равны, версии различает только поле version
static void test_same_size_versions_differ_by_version(void)
{
    TEST_ASSERT_EQUAL(sizeof(settings_v1_t), sizeof(settings_t));
    settings_t v2 = sample_v2();
    v2.version = 1;
    TEST_ASSERT_EQUAL(SET_LOAD_MIGRATED, settings_from_blob(&v2, sizeof(v2), &s));
    TEST_ASSERT_EQUAL(1, s.parallel);
    TEST_ASSERT_EQUAL(3700, s.cell_nominal_mv);
    v2.version = 3;
    TEST_ASSERT_EQUAL(SET_LOAD_DEFAULTS, settings_from_blob(&v2, sizeof(v2), &s));
}

static void assert_defaults_loaded(const void *blob, size_t size)
{
    memset(&s, 0xFF, sizeof(s));
    TEST_ASSERT_EQUAL(SET_LOAD_DEFAULTS, settings_from_blob(blob, size, &s));
    TEST_ASSERT_EQUAL_STRING("stub-ssid", s.wifi_ssid);
    TEST_ASSERT_TRUE(s.chat_ids[0] == 42);
    TEST_ASSERT_EQUAL(DEF_CELLS, s.cells);
    TEST_ASSERT_NULL(settings_validate(&s));
}

static void test_load_rejects_garbage(void)
{
    const uint8_t junk[37] = { 0xFF };
    assert_defaults_loaded(junk, sizeof(junk));
    assert_defaults_loaded(junk, 3);
    assert_defaults_loaded(NULL, 0);

    settings_v1_t v1 = sample_v1();
    v1.magic ^= 1;
    assert_defaults_loaded(&v1, sizeof(v1));
}

static void test_v1_wrong_size_rejected(void)
{
    static uint8_t buf[sizeof(settings_v1_t) + 8];
    const settings_v1_t v1 = sample_v1();
    memcpy(buf, &v1, sizeof(v1));
    assert_defaults_loaded(buf, sizeof(v1) - 1);
    assert_defaults_loaded(buf, sizeof(v1) + 8);
}

static void test_v2_truncated_rejected(void)
{
    const settings_t v2 = sample_v2();
    assert_defaults_loaded(&v2, sizeof(v2) - 1);
    assert_defaults_loaded(&v2, offsetof(settings_t, cells));
    assert_defaults_loaded(&v2, 8);
}

static void assert_all_terminated(void)
{
    TEST_ASSERT_EQUAL(sizeof(s.device_name) - 1, strlen(s.device_name));
    TEST_ASSERT_EQUAL(sizeof(s.wifi_ssid) - 1, strlen(s.wifi_ssid));
    TEST_ASSERT_EQUAL(sizeof(s.wifi_pass) - 1, strlen(s.wifi_pass));
    TEST_ASSERT_EQUAL(sizeof(s.tg_token) - 1, strlen(s.tg_token));
    TEST_ASSERT_EQUAL(sizeof(s.web_pass) - 1, strlen(s.web_pass));
    TEST_ASSERT_NULL(settings_validate(&s));
}

static void test_unterminated_strings(void)
{
    settings_v1_t v1 = sample_v1();
    memset(v1.device_name, 'n', sizeof(v1.device_name));
    memset(v1.wifi_ssid, 's', sizeof(v1.wifi_ssid));
    memset(v1.wifi_pass, 'p', sizeof(v1.wifi_pass));
    memset(v1.tg_token, 't', sizeof(v1.tg_token));
    memset(v1.web_pass, 'w', sizeof(v1.web_pass));
    TEST_ASSERT_EQUAL(SET_LOAD_MIGRATED, settings_from_blob(&v1, sizeof(v1), &s));
    assert_all_terminated();

    settings_t v2 = sample_v2();
    memset(v2.device_name, 'n', sizeof(v2.device_name));
    memset(v2.wifi_ssid, 's', sizeof(v2.wifi_ssid));
    memset(v2.wifi_pass, 'p', sizeof(v2.wifi_pass));
    memset(v2.tg_token, 't', sizeof(v2.tg_token));
    memset(v2.web_pass, 'w', sizeof(v2.web_pass));
    TEST_ASSERT_EQUAL(SET_LOAD_OK, settings_from_blob(&v2, sizeof(v2), &s));
    assert_all_terminated();
}

static void test_defaults_keep_network(void)
{
    s = sample_v2();
    s.chat_ids[2] = -7;
    settings_defaults(&s, true);
    TEST_ASSERT_EQUAL_STRING("home2", s.wifi_ssid);
    TEST_ASSERT_TRUE(s.chat_ids[2] == -7);
    TEST_ASSERT_EQUAL(DEF_CELLS, s.cells);
    TEST_ASSERT_EQUAL(DEF_PARALLEL, s.parallel);
    TEST_ASSERT_EQUAL(DEF_CELL_NOMINAL_mV, s.cell_nominal_mv);
}

static void test_cells_50_and_64_valid(void)
{
    defaults();
    s.cells = 50; TEST_ASSERT_NULL(settings_validate(&s));
    s.cells = 64; TEST_ASSERT_NULL(settings_validate(&s));
    s.cells = 1;  TEST_ASSERT_NULL(settings_validate(&s));
}

static void test_cells_65_invalid(void)
{
    defaults();
    s.cells = 65; TEST_ASSERT_EQUAL_STRING("Кількість ячейок: 1…64", settings_validate(&s));
    s.cells = 0;  TEST_ASSERT_EQUAL_STRING("Кількість ячейок: 1…64", settings_validate(&s));
}

static void test_parallel_range(void)
{
    defaults();
    s.parallel = 50; TEST_ASSERT_NULL(settings_validate(&s));
    s.parallel = 51; TEST_ASSERT_EQUAL_STRING("Паралельних груп: 1…50", settings_validate(&s));
    s.parallel = 0;  TEST_ASSERT_EQUAL_STRING("Паралельних груп: 1…50", settings_validate(&s));
}

static void set_thresholds(uint16_t off, uint16_t on, uint16_t f_off, uint16_t f_on)
{
    s.cell_off_mv = off;
    s.cell_on_mv = on;
    s.cell_force_off_mv = f_off;
    s.cell_force_on_mv = f_on;
}

static void test_single_cell_lfp_thresholds_valid(void)
{
    defaults();
    s.cells = 1;
    s.cell_nominal_mv = 3200;
    set_thresholds(3550, 3400, 3200, 3000);
    TEST_ASSERT_NULL(settings_validate(&s));
}

static void test_lto_low_thresholds_valid(void)
{
    defaults();
    s.cell_nominal_mv = 2400;
    set_thresholds(2700, 2500, 2200, 2000);
    TEST_ASSERT_NULL(settings_validate(&s));
}

static void test_nominal_range(void)
{
    static const char *err = "Номінал ячейки: 1.000…4.500 В";
    defaults();
    s.cell_nominal_mv = 0;    TEST_ASSERT_EQUAL_STRING(err, settings_validate(&s));
    s.cell_nominal_mv = 999;  TEST_ASSERT_EQUAL_STRING(err, settings_validate(&s));
    s.cell_nominal_mv = 4501; TEST_ASSERT_EQUAL_STRING(err, settings_validate(&s));
    s.cell_nominal_mv = 1000; TEST_ASSERT_NULL(settings_validate(&s));
    s.cell_nominal_mv = 4500; TEST_ASSERT_NULL(settings_validate(&s));
}

static void test_threshold_limits(void)
{
    static const char *err = "Поріг вимкнення: 1.000…4.500 В на ячейку";
    defaults();
    set_thresholds(4500, 3900, 3700, 3600); TEST_ASSERT_NULL(settings_validate(&s));
    set_thresholds(4501, 3900, 3700, 3600); TEST_ASSERT_EQUAL_STRING(err, settings_validate(&s));
    set_thresholds(999, 900, 800, 700);     TEST_ASSERT_EQUAL_STRING(err, settings_validate(&s));
    set_thresholds(1300, 1200, 1100, 1000); TEST_ASSERT_NULL(settings_validate(&s));
    set_thresholds(1300, 1200, 1100, 999);
    TEST_ASSERT_EQUAL_STRING("Аварійний поріг: від 1.000 В", settings_validate(&s));
}

// Порядок порогов — те же правила и тексты, что в 1.4.2
static void test_threshold_order_unchanged(void)
{
    static const char *on_err = "Порог включения должен быть ниже порога выключения";
    static const char *foff_err = "Аварийное «до» должно быть не выше порога включения";
    static const char *fon_err = "Аварийное «включить» должно быть ниже аварийного «до»";
    defaults();
    TEST_ASSERT_EQUAL(4050, s.cell_off_mv);
    TEST_ASSERT_EQUAL(3900, s.cell_on_mv);
    TEST_ASSERT_EQUAL(3700, s.cell_force_off_mv);
    TEST_ASSERT_EQUAL(3600, s.cell_force_on_mv);
    TEST_ASSERT_NULL(settings_validate(&s));

    set_thresholds(4050, 4050, 3700, 3600); TEST_ASSERT_EQUAL_STRING(on_err, settings_validate(&s));
    set_thresholds(4050, 4049, 3700, 3600); TEST_ASSERT_NULL(settings_validate(&s));
    set_thresholds(4050, 3900, 3901, 3600); TEST_ASSERT_EQUAL_STRING(foff_err, settings_validate(&s));
    set_thresholds(4050, 3900, 3900, 3600); TEST_ASSERT_NULL(settings_validate(&s));
    set_thresholds(4050, 3900, 3700, 3700); TEST_ASSERT_EQUAL_STRING(fon_err, settings_validate(&s));
    set_thresholds(4050, 3900, 3700, 3699); TEST_ASSERT_NULL(settings_validate(&s));
}

static set_off_check_t check_off(uint16_t nominal, uint16_t off)
{
    s.cell_nominal_mv = nominal;
    s.cell_off_mv = off;
    return settings_check_off(&s);
}

static void test_off_check_usual_setups(void)
{
    defaults();
    TEST_ASSERT_EQUAL(SET_OFF_USUAL, settings_check_off(&s));          // 13S 4.05 / 3.7
    TEST_ASSERT_EQUAL(SET_OFF_USUAL, check_off(3200, 3550));
}

static void test_off_check_typos(void)
{
    defaults();
    TEST_ASSERT_EQUAL(SET_OFF_HIGH, check_off(3700, 4500));
    TEST_ASSERT_EQUAL(SET_OFF_LOW, check_off(3700, 1100));
}

// Сами границы — номинал и 1.17 × номинал — обычные
static void test_off_check_boundaries(void)
{
    defaults();
    TEST_ASSERT_EQUAL(SET_OFF_LOW, check_off(3700, 3699));
    TEST_ASSERT_EQUAL(SET_OFF_USUAL, check_off(3700, 3700));
    TEST_ASSERT_EQUAL(SET_OFF_USUAL, check_off(3700, 4329));           // ровно 1.17
    TEST_ASSERT_EQUAL(SET_OFF_HIGH, check_off(3700, 4330));
    TEST_ASSERT_EQUAL(SET_OFF_USUAL, check_off(3201, 3745));           // 1.17 × 3201 = 3745.17
    TEST_ASSERT_EQUAL(SET_OFF_HIGH, check_off(3201, 3746));
    TEST_ASSERT_EQUAL(SET_OFF_USUAL, check_off(4500, 4500));
    TEST_ASSERT_EQUAL(SET_OFF_HIGH, check_off(1000, 4500));
}

static void test_grid_currents_validated(void)
{
    static const char *lost_err = "Ток «сеть пропала»: 0…100 А";
    static const char *back_err = "Ток «сеть вернулась»: от 0 А";
    defaults();
    s.grid_back_a = 0;         TEST_ASSERT_NULL(settings_validate(&s));
    s.grid_back_a = -0.0f;     TEST_ASSERT_NULL(settings_validate(&s));   // форма печатает %.1f
    s.grid_back_a = -0.1f;     TEST_ASSERT_EQUAL_STRING(back_err, settings_validate(&s));
    s.grid_back_a = NAN;       TEST_ASSERT_EQUAL_STRING(back_err, settings_validate(&s));
    s.grid_back_a = -INFINITY; TEST_ASSERT_EQUAL_STRING(back_err, settings_validate(&s));
    s.grid_back_a = INFINITY;  TEST_ASSERT_EQUAL_STRING(back_err, settings_validate(&s));
    defaults();
    s.grid_lost_a = NAN;       TEST_ASSERT_EQUAL_STRING(lost_err, settings_validate(&s));
    s.grid_lost_a = INFINITY;  TEST_ASSERT_EQUAL_STRING(lost_err, settings_validate(&s));
    s.grid_lost_a = 100;       TEST_ASSERT_NULL(settings_validate(&s));
}

static void assert_grid_loaded(float lost, float back, float want_lost, float want_back)
{
    settings_v1_t v1 = sample_v1();
    v1.grid_lost_a = lost;
    v1.grid_back_a = back;
    TEST_ASSERT_EQUAL(SET_LOAD_MIGRATED, settings_from_blob(&v1, sizeof(v1), &s));
    TEST_ASSERT_TRUE(s.grid_lost_a == want_lost);
    TEST_ASSERT_TRUE(s.grid_back_a == want_back);
    TEST_ASSERT_NULL(settings_validate(&s));
    TEST_ASSERT_EQUAL(14, s.cells);

    settings_t v2 = sample_v2();
    v2.grid_lost_a = lost;
    v2.grid_back_a = back;
    TEST_ASSERT_EQUAL(SET_LOAD_OK, settings_from_blob(&v2, sizeof(v2), &s));
    TEST_ASSERT_TRUE(s.grid_lost_a == want_lost);
    TEST_ASSERT_TRUE(s.grid_back_a == want_back);
    TEST_ASSERT_NULL(settings_validate(&s));
    TEST_ASSERT_EQUAL(50, s.cells);
}

// 1.4.2 принимала такие токи. Из-за них нельзя терять S и пороги: сброс дал бы 13S на чужой сборке.
static void test_old_grid_currents_repaired_on_load(void)
{
    assert_grid_loaded(2.5f, 0, 2.5f, 0);
    assert_grid_loaded(2.5f, -1, 2.5f, 0);
    assert_grid_loaded(0.3f, NAN, 0.3f, 0);
    assert_grid_loaded(2.5f, -INFINITY, 2.5f, 0);
    assert_grid_loaded(NAN, 0.7f, DEF_GRID_LOST_A, DEF_GRID_BACK_A);
}

static void test_nominal_v(void)
{
    defaults();
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 48.1f, settings_nominal_v(&s));   // как в 1.4.2: 13 × 3.7 В
    s.cells = 16;
    s.cell_nominal_mv = 3200;
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 51.2f, settings_nominal_v(&s));
    s.parallel = 8;                                                    // P на расчёт не влияет
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 51.2f, settings_nominal_v(&s));
}

static void test_parse_chats(void)
{
    int64_t ids[SET_MAX_CHATS];
    TEST_ASSERT_EQUAL(3, settings_parse_chats("1, 2,-100", ids));
    TEST_ASSERT_TRUE(ids[0] == 1 && ids[1] == 2 && ids[2] == -100 && ids[3] == 0);
}

void run_settings_tests(void)
{
    RUN_TEST(test_migrate_v1_keeps_everything);
    RUN_TEST(test_migrate_unaligned_blob);
    RUN_TEST(test_load_v2_as_is);
    RUN_TEST(test_same_size_versions_differ_by_version);
    RUN_TEST(test_load_rejects_garbage);
    RUN_TEST(test_v1_wrong_size_rejected);
    RUN_TEST(test_v2_truncated_rejected);
    RUN_TEST(test_unterminated_strings);
    RUN_TEST(test_defaults_keep_network);
    RUN_TEST(test_cells_50_and_64_valid);
    RUN_TEST(test_cells_65_invalid);
    RUN_TEST(test_parallel_range);
    RUN_TEST(test_single_cell_lfp_thresholds_valid);
    RUN_TEST(test_lto_low_thresholds_valid);
    RUN_TEST(test_nominal_range);
    RUN_TEST(test_threshold_limits);
    RUN_TEST(test_threshold_order_unchanged);
    RUN_TEST(test_off_check_usual_setups);
    RUN_TEST(test_off_check_typos);
    RUN_TEST(test_off_check_boundaries);
    RUN_TEST(test_grid_currents_validated);
    RUN_TEST(test_old_grid_currents_repaired_on_load);
    RUN_TEST(test_nominal_v);
    RUN_TEST(test_parse_chats);
}
