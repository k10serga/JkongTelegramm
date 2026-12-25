#include <string.h>
#include "unity.h"
#include "device_id.h"

static const uint8_t MAC[6] = {0xA1, 0xB2, 0xC3, 0xD4, 0xE5, 0xF6};

static void test_id_format(void)
{
    char o[DEVICE_ID_LEN];
    device_id_format(MAC, o);
    TEST_ASSERT_EQUAL_STRING("SPS-A1B2C3D4E5F6", o);
}

static void test_id_leading_zeros(void)
{
    const uint8_t m[6] = {0, 1, 2, 3, 4, 5};
    char o[DEVICE_ID_LEN];
    device_id_format(m, o);
    TEST_ASSERT_EQUAL_STRING("SPS-000102030405", o);
}

static void test_ap_ssid(void)
{
    char o[33];
    device_ap_ssid_format(MAC, o, sizeof(o));
    TEST_ASSERT_EQUAL_STRING("SPS-Setup-E5F6", o);
}

// Маленький буфер: строка обрезается, за cap ничего не пишется
static void test_ap_ssid_small_cap(void)
{
    char o[8];
    memset(o, '#', sizeof(o));
    device_ap_ssid_format(MAC, o, 5);
    TEST_ASSERT_EQUAL_STRING("SPS-", o);
    TEST_ASSERT_EQUAL_CHAR('#', o[5]);
    memset(o, '#', sizeof(o));
    device_ap_ssid_format(MAC, o, 0);
    TEST_ASSERT_EQUAL_CHAR('#', o[0]);
}

void run_device_id_tests(void)
{
    UnitySetTestFile(__FILE__);
    RUN_TEST(test_id_format);
    RUN_TEST(test_id_leading_zeros);
    RUN_TEST(test_ap_ssid);
    RUN_TEST(test_ap_ssid_small_cap);
}
