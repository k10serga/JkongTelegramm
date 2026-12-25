# Тесты чистых модулей на ПК (без ESP-IDF). Запуск: host_test/run.sh
cmake_minimum_required(VERSION 3.16)
project(host_test C)

# test_*.c подхватываются сами: новый файл объявляет run_<имя>_tests() и вызывается из test_main.c
file(GLOB TEST_SRCS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/test_*.c)

# Чистые модули прошивки
set(PURE_SRCS
    ../main/jk_proto.c
    ../main/batt.c
)

add_executable(tests unity/unity.c ${TEST_SRCS} ${PURE_SRCS})
target_include_directories(tests PRIVATE unity ../main)
target_compile_options(tests PRIVATE -std=c11 -Wall -Wextra -Werror)
