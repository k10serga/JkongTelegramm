#include "batt.h"
#include <stdio.h>
#include <string.h>

_Static_assert(JK_MAX_CELLS <= BATT_MAX_CELLS, "модель батареи меньше кадра JK");

#define CELLS_PER_LINE 4
#define ELLIPSIS       "…"
#define ELLIPSIS_LEN   (sizeof(ELLIPSIS) - 1)

void batt_from_jk(const jk_bms_data_t *jk, batt_data_t *out)
{
    memset(out, 0, sizeof(*out));
    out->cell_count = jk->cell_count;
    memcpy(out->cell_mv, jk->cell_mv, jk->cell_count * sizeof(jk->cell_mv[0]));
    out->cell_min_mv  = jk->cell_min_mv;
    out->cell_max_mv  = jk->cell_max_mv;
    out->cell_min_num = jk->cell_min_num;
    out->cell_max_num = jk->cell_max_num;
    out->voltage_mv   = jk->voltage_mv;
    out->current_ma   = jk->current_ma;
    out->soc          = jk->soc;
    out->temp_count   = 3;
    out->temp_c[0]    = jk->temp_mos;
    out->temp_c[1]    = jk->temp_t1;
    out->temp_c[2]    = jk->temp_t2;
    out->cycles       = jk->cycles;
    out->capacity_ah  = jk->capacity_ah;
    out->alarms       = jk->alarms;
    out->status       = jk->status;
}

void batt_recalc_minmax(batt_data_t *b)
{
    b->cell_min_mv = b->cell_max_mv = 0;
    b->cell_min_num = b->cell_max_num = 0;
    for (int i = 0; i < b->cell_count && i < BATT_MAX_CELLS; i++) {
        const uint16_t mv = b->cell_mv[i];
        if (!i || mv < b->cell_min_mv) { b->cell_min_mv = mv; b->cell_min_num = i + 1; }
        if (!i || mv > b->cell_max_mv) { b->cell_max_mv = mv; b->cell_max_num = i + 1; }
    }
}

const char *batt_alarm_name(int bit)
{
    return jk_bms_alarm_name(bit);
}

size_t batt_cells_text(const batt_data_t *b, char *out, size_t cap)
{
    if (!cap) return 0;
    out[0] = '\0';
    const int count = b->cell_count < BATT_MAX_CELLS ? b->cell_count : BATT_MAX_CELLS;
    size_t len = 0;
    for (int i = 0; i < count; i++) {
        const char *sep  = !i ? "" : (i % CELLS_PER_LINE) ? "  " : "\n";
        const char *mark = (i + 1 == b->cell_max_num) ? "⬆" : (i + 1 == b->cell_min_num) ? "⬇" : "";
        char item[32];
        const size_t n = (size_t)snprintf(item, sizeof(item), "%s%2d: %u.%03u%s", sep, i + 1,
                                          b->cell_mv[i] / 1000u, b->cell_mv[i] % 1000u, mark);
        // пока впереди есть ещё ячейки, держим место под «…»
        const size_t reserve = i + 1 < count ? ELLIPSIS_LEN : 0;
        if (len + n + reserve >= cap) {
            if (len + ELLIPSIS_LEN < cap) {
                memcpy(out + len, ELLIPSIS, ELLIPSIS_LEN + 1);
                len += ELLIPSIS_LEN;
            }
            break;
        }
        memcpy(out + len, item, n + 1);
        len += n;
    }
    return len;
}

bool batt_cells_mismatch(uint8_t bms_cells, uint8_t set_cells)
{
    return bms_cells > 0 && bms_cells < JK_MAX_CELLS && bms_cells != set_cells;
}

bool batt_cells_truncated(uint8_t bms_cells, uint8_t set_cells)
{
    return bms_cells == JK_MAX_CELLS && set_cells > JK_MAX_CELLS;
}
