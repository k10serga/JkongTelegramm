#include "unity.h"

void run_jk_proto_tests(void);

void setUp(void) {}
void tearDown(void) {}

int main(void)
{
    UNITY_BEGIN();
    run_jk_proto_tests();
    return UNITY_END();
}
