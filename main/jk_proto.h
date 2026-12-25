#pragma once
/*
 * Разбор кадров JK BMS (протокол "NW"). Чистый модуль без ESP-IDF — тестируется на ПК (host_test/).
 */
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#define JK_MAX_CELLS 32

typedef struct {
    uint8_t  cell_count;
    uint16_t cell_mv[JK_MAX_CELLS];
    uint16_t cell_min_mv, cell_max_mv;
    uint8_t  cell_min_num, cell_max_num;  // номера ячеек, с 1
    uint32_t voltage_mv;                  // общее напряжение (0x83)
    int32_t  current_ma;                  // + заряд, - разряд (0x84)
    uint16_t current_raw;
    uint8_t  soc;                         // % (0x85)
    int8_t   temp_mos, temp_t1, temp_t2;  // °C (0x80..0x82)
    uint16_t cycles;                      // (0x87)
    uint32_t capacity_ah;                 // ёмкость из настроек BMS (0xAA), 0 если нет
    uint16_t alarms;                      // биты тревог (0x8B)
    uint16_t status;                      // (0x8C)
    uint8_t  protocol;                    // версия протокола (0xC0)
    bool     has_protocol;
} jk_bms_data_t;

// current_sign < 0 инвертирует знак тока. При false *out не меняется.
bool        jk_proto_parse(const uint8_t *frame, size_t len, int8_t current_sign, jk_bms_data_t *out);
// Причина отказа последнего разбора; при успехе — пометка о неизвестном поле или "".
const char *jk_proto_last_error(void);
// 16-битная сумма байт (CRC кадра)
uint16_t    jk_proto_sum(const uint8_t *p, size_t n);
// Название тревоги по номеру бита поля 0x8B
const char *jk_bms_alarm_name(int bit);
