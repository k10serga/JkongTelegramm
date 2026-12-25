#pragma once
/*
 * Нейтральная модель батареи: с ней работает вся прошивка, независимо от того, какая BMS подключена.
 * Чистый модуль без ESP-IDF — тестируется на ПК (host_test/).
 */
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "jk_proto.h"

#define BATT_MAX_CELLS 64
#define BATT_MAX_TEMPS 4

typedef struct {
    uint8_t  cell_count;                 // 0 = BMS не отдаёт ячейки
    uint16_t cell_mv[BATT_MAX_CELLS];
    uint16_t cell_min_mv, cell_max_mv;
    uint8_t  cell_min_num, cell_max_num; // с 1
    uint32_t voltage_mv;
    int32_t  current_ma;                 // + заряд, - разряд
    uint8_t  soc;                        // %
    uint8_t  temp_count;
    int8_t   temp_c[BATT_MAX_TEMPS];     // для JK: [0]=MOS, [1]=T1, [2]=T2
    uint16_t cycles;
    uint32_t capacity_ah;                // 0 = неизвестно
    uint32_t alarms;                     // биты тревог драйвера
    uint16_t status;
} batt_data_t;

void        batt_from_jk(const jk_bms_data_t *jk, batt_data_t *out);
// Пересчитать минимум/максимум по cell_mv[0..cell_count-1]
void        batt_recalc_minmax(batt_data_t *b);
const char *batt_alarm_name(int bit);    // пока отдаёт jk_bms_alarm_name
// BMS видит не столько ячеек, сколько задано в настройках. При JK_MAX_CELLS ячеек сравнивать нельзя:
// это предел разбора, у самой BMS их может быть больше.
bool        batt_cells_mismatch(uint8_t bms_cells, uint8_t set_cells);
// В сборке больше ячеек, чем помещается в разбор: показана только часть
bool        batt_cells_truncated(uint8_t bms_cells, uint8_t set_cells);
// Текст ячеек строками по 4, напряжения в вольтах (⬆ максимум, ⬇ минимум).
// Возвращает длину; если не влезает, обрезает по границе ячейки и ставит «…» (при cap < 4 — пустая строка).
size_t      batt_cells_text(const batt_data_t *b, char *out, size_t cap);
