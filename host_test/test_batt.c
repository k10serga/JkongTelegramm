#include <string.h>
#include "unity.h"
#include "batt.h"

static batt_data_t b;

// 64 ячейки: 3900 мВ, минимум в #50, максимум в #64
static void fill64(void)
{
    memset(&b, 0, sizeof(b));
    b.cell_count = 64;
    for (int i = 0; i < 64; i++) b.cell_mv[i] = 3900;
    b.cell_mv[49] = 3100;
    b.cell_mv[63] = 4150;
    batt_recalc_minmax(&b);
}

// Строка — корректный UTF-8 без оборванных последовательностей
static int utf8_ok(const char *s)
{
    const unsigned char *p = (const unsigned char *)s;
    while (*p) {
        int n = *p < 0x80 ? 0 : (*p & 0xE0) == 0xC0 ? 1 : (*p & 0xF0) == 0xE0 ? 2 : (*p & 0xF8) == 0xF0 ? 3 : -1;
        if (n < 0) return 0;
        for (p++; n; n--, p++) if ((*p & 0xC0) != 0x80) return 0;
    }
    return 1;
}

static void test_from_jk_copies_and_maps_temps(void)
{
    jk_bms_data_t jk = {
        .cell_count = 2, .cell_mv = {3300, 3310}, .cell_min_mv = 3300, .cell_max_mv = 3310,
        .cell_min_num = 1, .cell_max_num = 2, .voltage_mv = 52800, .current_ma = -12340, .soc = 87,
        .temp_mos = 30, .temp_t1 = -5, .temp_t2 = 21, .cycles = 42, .capacity_ah = 100,
        .alarms = 0x8004, .status = 7,
    };
    memset(&b, 0xAA, sizeof(b));
    batt_from_jk(&jk, &b);
    TEST_ASSERT_EQUAL(2, b.cell_count);
    TEST_ASSERT_EQUAL(3300, b.cell_mv[0]);
    TEST_ASSERT_EQUAL(3310, b.cell_mv[1]);
    TEST_ASSERT_EQUAL(0, b.cell_mv[63]);
    TEST_ASSERT_EQUAL(3300, b.cell_min_mv);
    TEST_ASSERT_EQUAL(3310, b.cell_max_mv);
    TEST_ASSERT_EQUAL(1, b.cell_min_num);
    TEST_ASSERT_EQUAL(2, b.cell_max_num);
    TEST_ASSERT_EQUAL(52800, b.voltage_mv);
    TEST_ASSERT_EQUAL(-12340, b.current_ma);
    TEST_ASSERT_EQUAL(87, b.soc);
    TEST_ASSERT_EQUAL(3, b.temp_count);
    TEST_ASSERT_EQUAL(30, b.temp_c[0]);
    TEST_ASSERT_EQUAL(-5, b.temp_c[1]);
    TEST_ASSERT_EQUAL(21, b.temp_c[2]);
    TEST_ASSERT_EQUAL(0, b.temp_c[3]);
    TEST_ASSERT_EQUAL(42, b.cycles);
    TEST_ASSERT_EQUAL(100, b.capacity_ah);
    TEST_ASSERT_EQUAL_HEX32(0x8004, b.alarms);
    TEST_ASSERT_EQUAL(7, b.status);
}

static void test_minmax_recalc_64_cells(void)
{
    fill64();
    TEST_ASSERT_EQUAL(3100, b.cell_min_mv);
    TEST_ASSERT_EQUAL(4150, b.cell_max_mv);
    TEST_ASSERT_EQUAL(50, b.cell_min_num);
    TEST_ASSERT_EQUAL(64, b.cell_max_num);
}

static void test_minmax_zero_cells(void)
{
    fill64();
    b.cell_count = 0;
    batt_recalc_minmax(&b);
    TEST_ASSERT_EQUAL(0, b.cell_min_mv);
    TEST_ASSERT_EQUAL(0, b.cell_max_mv);
    TEST_ASSERT_EQUAL(0, b.cell_min_num);
    TEST_ASSERT_EQUAL(0, b.cell_max_num);
}

static void test_cells_text_rows_of_four_with_marks(void)
{
    memset(&b, 0, sizeof(b));
    b.cell_count = 5;
    const uint16_t mv[5] = {3901, 3050, 4005, 3900, 3900};
    memcpy(b.cell_mv, mv, sizeof(mv));
    batt_recalc_minmax(&b);
    char buf[256];
    size_t n = batt_cells_text(&b, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING(" 1: 3.901   2: 3.050⬇   3: 4.005⬆   4: 3.900\n 5: 3.900", buf);
    TEST_ASSERT_EQUAL(strlen(buf), n);
}

static void test_cells_text_64_fits(void)
{
    fill64();
    char buf[4096];
    size_t n = batt_cells_text(&b, buf, sizeof(buf));
    TEST_ASSERT_TRUE(n < 4096);
    TEST_ASSERT_EQUAL(strlen(buf), n);
    TEST_ASSERT_NOT_NULL(strstr(buf, "64: 4.150⬆"));
    TEST_ASSERT_NOT_NULL(strstr(buf, "50: 3.100⬇"));
    TEST_ASSERT_NULL(strstr(buf, "…"));
}

static void test_cells_text_truncates_small_buffer(void)
{
    fill64();
    char buf[40];
    batt_cells_text(&b, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("…", buf + strlen(buf) - strlen("…"));
}

// Любой размер буфера: без выхода за границу и без разрезанных символов
static void test_cells_text_every_cap(void)
{
    fill64();
    char full[1500];
    const size_t total = batt_cells_text(&b, full, sizeof(full));
    for (size_t cap = 0; cap <= total + 2; cap++) {
        char buf[1600];
        memset(buf, 0x55, sizeof(buf));
        const size_t n = batt_cells_text(&b, buf, cap);
        for (size_t i = cap; i < sizeof(buf); i++) TEST_ASSERT_EQUAL_HEX8(0x55, buf[i]);
        if (cap == 0) { TEST_ASSERT_EQUAL(0, n); continue; }
        TEST_ASSERT_EQUAL(strlen(buf), n);
        TEST_ASSERT_TRUE(n < cap);
        TEST_ASSERT_TRUE(utf8_ok(buf));
        if (cap < 4)          TEST_ASSERT_EQUAL_STRING("", buf);
        else if (cap <= total) TEST_ASSERT_EQUAL_STRING("…", buf + n - strlen("…"));
        else                  TEST_ASSERT_EQUAL_STRING(full, buf);
    }
}

static void test_zero_cells_text(void)
{
    memset(&b, 0, sizeof(b));
    char buf[16] = "мусор";
    TEST_ASSERT_EQUAL(0, batt_cells_text(&b, buf, sizeof(buf)));
    TEST_ASSERT_EQUAL_STRING("", buf);
}

static void test_cells_mismatch(void)
{
    TEST_ASSERT_FALSE(batt_cells_mismatch(13, 13));
    TEST_ASSERT_FALSE(batt_cells_mismatch(0, 13));      // BMS не отдаёт ячейки
    TEST_ASSERT_TRUE(batt_cells_mismatch(1, 13));
    TEST_ASSERT_TRUE(batt_cells_mismatch(14, 13));
    TEST_ASSERT_TRUE(batt_cells_mismatch(31, 32));
    TEST_ASSERT_FALSE(batt_cells_mismatch(32, 40));     // 32 — предел разбора, у BMS может быть больше
    TEST_ASSERT_FALSE(batt_cells_mismatch(32, 13));
}

static void test_cells_truncated(void)
{
    TEST_ASSERT_TRUE(batt_cells_truncated(32, 33));
    TEST_ASSERT_TRUE(batt_cells_truncated(32, 64));
    TEST_ASSERT_FALSE(batt_cells_truncated(32, 32));
    TEST_ASSERT_FALSE(batt_cells_truncated(20, 40));    // показаны все 20, это расхождение, а не обрезка
    TEST_ASSERT_FALSE(batt_cells_truncated(0, 40));
    TEST_ASSERT_FALSE(batt_cells_truncated(13, 13));
}

static void test_alarm_names(void)
{
    TEST_ASSERT_EQUAL_STRING("низкая ёмкость", batt_alarm_name(0));
    TEST_ASSERT_EQUAL_STRING("защита 309_B", batt_alarm_name(13));
    TEST_ASSERT_EQUAL_STRING("неизвестная тревога", batt_alarm_name(31));
    TEST_ASSERT_EQUAL_STRING("неизвестная тревога", batt_alarm_name(-1));
}

void run_batt_tests(void)
{
    RUN_TEST(test_from_jk_copies_and_maps_temps);
    RUN_TEST(test_minmax_recalc_64_cells);
    RUN_TEST(test_minmax_zero_cells);
    RUN_TEST(test_cells_text_rows_of_four_with_marks);
    RUN_TEST(test_cells_text_64_fits);
    RUN_TEST(test_cells_text_truncates_small_buffer);
    RUN_TEST(test_cells_text_every_cap);
    RUN_TEST(test_zero_cells_text);
    RUN_TEST(test_cells_mismatch);
    RUN_TEST(test_cells_truncated);
    RUN_TEST(test_alarm_names);
}
