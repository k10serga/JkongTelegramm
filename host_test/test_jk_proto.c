#include <string.h>
#include "unity.h"
#include "jk_proto.h"

static uint8_t       f[256];
static jk_bms_data_t d;

// Кадр: 4E 57 | LEN(2) | TERMINAL(4) | CMD | SRC | TYPE | поля | RECORD(4) | 68 | CRC(4)
static size_t make_frame(uint8_t *buf, const uint8_t *fields, size_t n)
{
    const size_t len = 11 + n + 9;
    memset(buf, 0, len);
    buf[0] = 0x4E;
    buf[1] = 0x57;
    buf[2] = (uint8_t)((len - 2) >> 8);
    buf[3] = (uint8_t)(len - 2);
    buf[8] = 0x06;
    buf[10] = 0x01;                       // тип: ответ
    memcpy(buf + 11, fields, n);
    buf[len - 5] = 0x68;
    uint16_t crc = jk_proto_sum(buf, len - 4);
    buf[len - 2] = (uint8_t)(crc >> 8);
    buf[len - 1] = (uint8_t)crc;
    return len;
}

#define FRAME(...) make_frame(f, (const uint8_t[]){__VA_ARGS__}, sizeof((const uint8_t[]){__VA_ARGS__}))

// 0x83 = 52.80 В, 0x84 = заряд 12.34 А (новый протокол), 0x85 = 87 %
#define F_VOLT 0x83, 0x14, 0xA0
#define F_CURR 0x84, 0x84, 0xD2
#define F_SOC  0x85, 87

// 0x79: cnt ячеек, ячейка c = 3300 + c мВ, плюс обязательные поля и прочее
static size_t make_cells_frame(uint8_t *buf, int cnt, uint16_t current_raw)
{
    uint8_t fl[200];
    size_t n = 0;
    fl[n++] = 0x79;
    fl[n++] = (uint8_t)(cnt * 3);
    for (int c = 0; c < cnt; c++) {
        uint16_t mv = (uint16_t)(3300 + c);
        fl[n++] = (uint8_t)(c + 1);
        fl[n++] = (uint8_t)(mv >> 8);
        fl[n++] = (uint8_t)mv;
    }
    const uint8_t rest[] = {
        0x80, 0x00, 25,
        F_VOLT,
        0x84, (uint8_t)(current_raw >> 8), (uint8_t)current_raw,
        F_SOC,
        0x8B, 0x00, 0x04,
        0xC0, 1,
    };
    memcpy(fl + n, rest, sizeof(rest));
    return make_frame(buf, fl, n + sizeof(rest));
}

static void test_parse_basic_16s(void)
{
    size_t n = make_cells_frame(f, 16, 0x8000 | 1234);
    TEST_ASSERT_TRUE(jk_proto_parse(f, n, 1, &d));
    TEST_ASSERT_EQUAL(16, d.cell_count);
    TEST_ASSERT_EQUAL(52800, d.voltage_mv);
    TEST_ASSERT_EQUAL(12340, d.current_ma);
    TEST_ASSERT_EQUAL(87, d.soc);
    TEST_ASSERT_EQUAL(3300, d.cell_min_mv); TEST_ASSERT_EQUAL(1, d.cell_min_num);
    TEST_ASSERT_EQUAL(3315, d.cell_max_mv); TEST_ASSERT_EQUAL(16, d.cell_max_num);
    TEST_ASSERT_EQUAL(25, d.temp_mos); TEST_ASSERT_EQUAL_HEX16(0x0004, d.alarms);
}

static void test_current_sign_inverted(void)
{
    size_t n = make_cells_frame(f, 16, 0x8000 | 1234);
    TEST_ASSERT_TRUE(jk_proto_parse(f, n, -1, &d));
    TEST_ASSERT_EQUAL(-12340, d.current_ma);
}

static void test_discharge_new_protocol(void)
{
    size_t n = make_cells_frame(f, 16, 1234);
    TEST_ASSERT_TRUE(jk_proto_parse(f, n, 1, &d));
    TEST_ASSERT_EQUAL(-12340, d.current_ma);
}

static void test_old_protocol_offset(void)
{
    size_t n = FRAME(F_VOLT, 0x84, 0x29, 0x04, F_SOC, 0xC0, 0);   // 10000 + 500
    TEST_ASSERT_TRUE(jk_proto_parse(f, n, 1, &d));
    TEST_ASSERT_EQUAL(5000, d.current_ma);
}

static void test_negative_temp(void)
{
    size_t n = FRAME(0x81, 0x00, 105, F_VOLT, F_CURR, F_SOC);
    TEST_ASSERT_TRUE(jk_proto_parse(f, n, 1, &d));
    TEST_ASSERT_EQUAL(-5, d.temp_t1);
}

static void test_bad_crc_rejected(void)
{
    size_t n = FRAME(F_VOLT, F_CURR, F_SOC);
    f[n - 1] ^= 1;
    TEST_ASSERT_FALSE(jk_proto_parse(f, n, 1, &d));
    TEST_ASSERT_NOT_NULL(strstr(jk_proto_last_error(), "CRC"));
}

static void test_missing_soc_rejected(void)
{
    size_t n = FRAME(F_VOLT, F_CURR);
    TEST_ASSERT_FALSE(jk_proto_parse(f, n, 1, &d));
    TEST_ASSERT_EQUAL_STRING("в кадре нет обязательных полей", jk_proto_last_error());
}

static void test_soc_over_100_rejected(void)
{
    size_t n = FRAME(F_VOLT, F_CURR, 0x85, 101);
    TEST_ASSERT_FALSE(jk_proto_parse(f, n, 1, &d));
}

static void test_unknown_field_stops_but_keeps_parsed(void)
{
    size_t n = FRAME(F_VOLT, F_CURR, F_SOC, 0xFE, 0x87, 0x00, 0x07);
    TEST_ASSERT_TRUE(jk_proto_parse(f, n, 1, &d));
    TEST_ASSERT_EQUAL(52800, d.voltage_mv);
    TEST_ASSERT_EQUAL(87, d.soc);
    TEST_ASSERT_EQUAL(0, d.cycles);       // поле после неизвестного не разбирается
    TEST_ASSERT_NOT_NULL(strstr(jk_proto_last_error(), "0xFE"));
}

static void test_more_than_32_cells_clamped(void)
{
    size_t n = make_cells_frame(f, 40, 0x8000 | 1234);
    TEST_ASSERT_TRUE(jk_proto_parse(f, n, 1, &d));
    TEST_ASSERT_EQUAL(32, d.cell_count);
    TEST_ASSERT_EQUAL(3331, d.cell_max_mv);
    TEST_ASSERT_EQUAL(87, d.soc);         // поля после длинного 0x79 читаются
    TEST_ASSERT_EQUAL_STRING("", jk_proto_last_error());
}

void run_jk_proto_tests(void)
{
    UnitySetTestFile(__FILE__);
    RUN_TEST(test_parse_basic_16s);
    RUN_TEST(test_current_sign_inverted);
    RUN_TEST(test_discharge_new_protocol);
    RUN_TEST(test_old_protocol_offset);
    RUN_TEST(test_negative_temp);
    RUN_TEST(test_bad_crc_rejected);
    RUN_TEST(test_missing_soc_rejected);
    RUN_TEST(test_soc_over_100_rejected);
    RUN_TEST(test_unknown_field_stops_but_keeps_parsed);
    RUN_TEST(test_more_than_32_cells_clamped);
}
