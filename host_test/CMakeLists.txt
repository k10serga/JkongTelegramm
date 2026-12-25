# Тесты чистых модулей на ПК (без ESP-IDF). Запуск: host_test/run.sh
cmake_minimum_required(VERSION 3.16)
project(host_test C)

# test_*.c подхватываются сами: новый файл объявляет run_<имя>_tests() и вызывается из test_main.c
file(GLOB TEST_SRCS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/test_*.c)

# Чистые модули прошивки
set(PURE_SRCS
    ../main/jk_proto.c
    ../main/batt.c
    ../main/settings_logic.c
    ../main/device_id.c
)

# settings.c зависит от NVS: собирается с заглушками из stubs/, сама NVS — в test_settings_nvs.c
set(STUBBED_SRCS ../main/settings.c)

add_executable(tests unity/unity.c ${TEST_SRCS} ${PURE_SRCS} ${STUBBED_SRCS})
target_include_directories(tests PRIVATE unity stubs ../main)
target_compile_options(tests PRIVATE -std=c11 -Wall -Wextra -Werror
                       -include ${CMAKE_CURRENT_SOURCE_DIR}/secrets_stub.h)
