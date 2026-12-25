#include "jk_proto.h"
#include <stdarg.h>
#include <stdio.h>

/* Формат кадра описан в jk_bms.c. */
#define JK_HDR_LEN   11
#define JK_TAIL_LEN  9      // RECORD(4) + 0x68 + CRC(4)

static char s_error[128];

__attribute__((format(printf, 1, 2)))
static void set_error(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(s_error, sizeof(s_error), fmt, ap);
    va_end(ap);
}

const char *jk_proto_last_error(void) { return s_error; }

static inline uint16_t be16(const uint8_t *p) { return (uint16_t)((p[0] << 8) | p[1]); }
static inline uint32_t be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

uint16_t jk_proto_sum(const uint8_t *p, size_t n)
{
    uint32_t s = 0;
    for (size_t i = 0; i < n; i++) s += p[i];
    return (uint16_t)s;
}

// Длина данных поля после байта ID; -1 — неизвестное поле. 0x79 обрабатывается отдельно.
static int field_len(uint8_t id)
{
    switch (id) {
    case 0x80: case 0x81: case 0x82: case 0x83: case 0x84: return 2;
    case 0x85: case 0x86:                                  return 1;
    case 0x87:                                             return 2;
    case 0x89:                                             return 4;
    case 0x8A: case 0x8B: case 0x8C:                       return 2;
    case 0x9D: case 0xA9: case 0xAB: case 0xAC:
    case 0xAE: case 0xAF: case 0xB1: case 0xB3: case 0xB8:
    case 0xBB: case 0xBC: case 0xBD: case 0xC0:            return 1;
    case 0xAA: case 0xB5: case 0xB6: case 0xB9:            return 4;
    case 0xB2:                                             return 10;
    case 0xB4:                                             return 8;
    case 0xB7:                                             return 15;
    case 0xBA:                                             return 24;
    case 0xAD: case 0xB0: case 0xBE: case 0xBF:            return 2;
    default:
        if (id >= 0x8E && id <= 0x9C) return 2;   // уставки защит
        if (id >= 0x9E && id <= 0xA8) return 2;   // температурные уставки
        return -1;
    }
}

// Температура: 0..100 = плюс, 101..140 = минус (101 = -1 °C)
static int8_t jk_temp(uint16_t v) { return v > 100 ? -(int8_t)(v - 100) : (int8_t)v; }

static int32_t jk_current_ma(uint16_t raw, uint8_t protocol, bool has_protocol, int8_t current_sign)
{
    int32_t ca;   // в сотых долях ампера
    if (has_protocol && protocol == 0) {
        ca = (int32_t)raw - 10000;                  // старые прошивки: смещение 10000
    } else {
        ca = raw & 0x7FFF;                          // новые: старший бит = заряд
        if (!(raw & 0x8000)) ca = -ca;
    }
    return ca * 10 * (current_sign < 0 ? -1 : 1);
}

bool jk_proto_parse(const uint8_t *f, size_t len, int8_t current_sign, jk_bms_data_t *out)
{
    s_error[0] = '\0';
    if (len < JK_HDR_LEN + JK_TAIL_LEN || f[0] != 0x4E || f[1] != 0x57) return false;
    if ((size_t)be16(f + 2) + 2 != len) return false;
    if (f[len - 5] != 0x68) {
        set_error("нет маркера конца кадра");
        return false;
    }
    uint16_t crc = jk_proto_sum(f, len - 4);
    if (crc != be16(f + len - 2)) {
        set_error("CRC не совпала: %04X != %04X", crc, be16(f + len - 2));
        return false;
    }

    jk_bms_data_t d = {0};
    bool have_v = false, have_i = false, have_soc = false;
    size_t i = JK_HDR_LEN;
    const size_t end = len - JK_TAIL_LEN;

    while (i < end) {
        uint8_t id = f[i++];
        const uint8_t *p = f + i;
        int n = (id == 0x79) ? (i < end ? 1 + p[0] : -1) : field_len(id);
        if (n < 0) {
            set_error("неизвестное поле 0x%02X (смещение %u), дальше не разбираем", id, (unsigned)(i - 1));
            break;
        }
        if (i + n > end) break;

        switch (id) {
        case 0x79: {
            int cnt = p[0] / 3;
            if (cnt > JK_MAX_CELLS) cnt = JK_MAX_CELLS;
            d.cell_count = cnt;
            for (int c = 0; c < cnt; c++) d.cell_mv[c] = be16(p + 1 + c * 3 + 1);
            break;
        }
        case 0x80: d.temp_mos = jk_temp(be16(p)); break;
        case 0x81: d.temp_t1  = jk_temp(be16(p)); break;
        case 0x82: d.temp_t2  = jk_temp(be16(p)); break;
        case 0x83: d.voltage_mv = (uint32_t)be16(p) * 10; have_v = true; break;
        case 0x84: d.current_raw = be16(p); have_i = true; break;
        case 0x85: d.soc = p[0]; have_soc = true; break;
        case 0x87: d.cycles = be16(p); break;
        case 0x8B: d.alarms = be16(p); break;
        case 0x8C: d.status = be16(p); break;
        case 0xAA: d.capacity_ah = be32(p); break;
        case 0xC0: d.protocol = p[0]; d.has_protocol = true; break;
        default: break;
        }
        i += n;
    }

    if (!have_v || !have_i || !have_soc || d.soc > 100) {
        set_error("в кадре нет обязательных полей");
        return false;
    }
    d.current_ma = jk_current_ma(d.current_raw, d.protocol, d.has_protocol, current_sign);

    if (d.cell_count) {
        d.cell_min_mv = 0xFFFF;
        for (int c = 0; c < d.cell_count; c++) {
            if (d.cell_mv[c] < d.cell_min_mv) { d.cell_min_mv = d.cell_mv[c]; d.cell_min_num = c + 1; }
            if (d.cell_mv[c] > d.cell_max_mv) { d.cell_max_mv = d.cell_mv[c]; d.cell_max_num = c + 1; }
        }
    }
    *out = d;
    return true;
}

const char *jk_bms_alarm_name(int bit)
{
    static const char *names[] = {
        "низкая ёмкость", "перегрев MOS", "перенапряжение при заряде", "недонапряжение при разряде",
        "перегрев батареи", "перегрузка по току заряда", "перегрузка по току разряда",
        "разбаланс ячеек", "перегрев корпуса", "низкая температура батареи",
        "перенапряжение ячейки", "недонапряжение ячейки", "защита 309_A", "защита 309_B",
    };
    return (bit >= 0 && bit < (int)(sizeof(names) / sizeof(names[0]))) ? names[bit] : "неизвестная тревога";
}
