#include "unity.h"

void run_jk_proto_tests(void);
void run_batt_tests(void);
void run_settings_tests(void);
void run_settings_nvs_tests(void);
void run_device_id_tests(void);

void setUp(void) {}
void tearDown(void) {}

int main(void)
{
    UNITY_BEGIN();
    run_jk_proto_tests();
    run_batt_tests();
    run_settings_tests();
    run_settings_nvs_tests();
    run_device_id_tests();
    return UNITY_END();
}
