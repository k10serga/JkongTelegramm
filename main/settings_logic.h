#pragma once
/*
 * Логика настроек без NVS и ESP-IDF: формат, значения по умолчанию, проверка, перенос с 1.x.
 * Тестируется на ПК (host_test/test_settings.c).
 */
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#define SET_MAX_CHATS    4
#define SET_MAX_CELLS    64
#define SET_MAX_PARALLEL 50

#define SET_MAGIC   0x4A4B5354u   // "JKST"
#define SET_VERSION 2             // менять при любом изменении settings_t: по размеру версии не отличить

typedef struct {
    uint32_t magic;
    uint32_t version;

    char     device_name[32];
    char     wifi_ssid[33];
    char     wifi_pass[65];
    char     tg_token[64];
    int64_t  chat_ids[SET_MAX_CHATS];   // 0 = пусто
    char     web_pass[33];

    uint8_t  cells;                     // последовательно (S), 1..64
    uint16_t capacity_ah;               // ёмкость всей сборки; 0 = из BMS
    uint8_t  min_soc;
    uint16_t cell_off_mv, cell_on_mv, cell_force_on_mv, cell_force_off_mv;
    uint8_t  night_start, night_end;
    uint8_t  reserve_h;
    uint8_t  reserve_hyst_pct;
    uint16_t default_load_w;
    float    grid_lost_a, grid_back_a;
    int8_t   current_sign;

    // добавлено в версии 2
    uint8_t  parallel;                  // параллельных групп (P), 1..50; справочно, на расчёт энергии не влияет
    uint16_t cell_nominal_mv;           // номинал ячейки, 1000..4500
} settings_t;

// Формат прошивок 1.x (version = 1). Только для переноса, НЕ МЕНЯТЬ: так данные лежат во флеше у пользователей.
typedef struct {
    uint32_t magic;
    uint32_t version;

    char     device_name[32];
    char     wifi_ssid[33];
    char     wifi_pass[65];
    char     tg_token[64];
    int64_t  chat_ids[4];
    char     web_pass[33];

    uint8_t  cells;
    uint16_t capacity_ah;
    uint8_t  min_soc;
    uint16_t cell_off_mv, cell_on_mv, cell_force_on_mv, cell_force_off_mv;
    uint8_t  night_start, night_end;
    uint8_t  reserve_h;
    uint8_t  reserve_hyst_pct;
    uint16_t default_load_w;
    float    grid_lost_a, grid_back_a;
    int8_t   current_sign;
} settings_v1_t;

typedef enum {
    SET_LOAD_OK,         // настройки текущей версии, взяты как есть
    SET_LOAD_MIGRATED,   // перенесены с 1.x
    SET_LOAD_DEFAULTS,   // блок не распознан, значения по умолчанию
} set_load_t;

// Обычен ли порог «выключить» для номинала ячейки, который задал сам пользователь
typedef enum {
    SET_OFF_USUAL,
    SET_OFF_LOW,         // ниже номинала: заряд может вообще не включиться
    SET_OFF_HIGH,        // выше 1.17 × номинал: похоже на опечатку, возможен перезаряд
} set_off_check_t;

// Разобрать блок из NVS. Строки в out всегда завершены нулём, негодные токи определения сети исправлены;
// остальные значения не проверяются — см. settings_validate().
set_load_t  settings_from_blob(const void *blob, size_t size, settings_t *out);
void        settings_defaults(settings_t *s, bool keep_network);
const char *settings_validate(const settings_t *s);                // NULL = ок, иначе текст ошибки
set_off_check_t settings_check_off(const settings_t *s);           // не запрет: необычный порог нужно подтвердить
int         settings_parse_chats(const char *str, int64_t *out);   // "1,2,-100" -> кол-во
float       settings_nominal_v(const settings_t *s);               // номинальное напряжение пакета, В
