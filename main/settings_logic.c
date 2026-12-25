#include "settings_logic.h"
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <math.h>
#include "config.h"

// Хост-тесты задают значения сети через -include secrets_stub.h, тогда secrets.h не нужен
#if !defined(WIFI_SSID) && __has_include("secrets.h")
#include "secrets.h"
#endif
#ifndef WIFI_SSID
#define WIFI_SSID ""
#endif
#ifndef WIFI_PASS
#define WIFI_PASS ""
#endif
#ifndef TG_BOT_TOKEN
#define TG_BOT_TOKEN ""
#endif
#ifndef TG_CHAT_IDS
#define TG_CHAT_IDS ""
#endif

// Раскладка блока 1.x во флеше. Если что-то здесь не сошлось — чинить структуру, а не числа.
_Static_assert(sizeof(settings_v1_t) == 304, "settings_v1_t: размер");
_Static_assert(offsetof(settings_v1_t, device_name) == 8, "settings_v1_t: device_name");
_Static_assert(offsetof(settings_v1_t, wifi_ssid) == 40, "settings_v1_t: wifi_ssid");
_Static_assert(offsetof(settings_v1_t, wifi_pass) == 73, "settings_v1_t: wifi_pass");
_Static_assert(offsetof(settings_v1_t, tg_token) == 138, "settings_v1_t: tg_token");
_Static_assert(offsetof(settings_v1_t, chat_ids) == 208, "settings_v1_t: chat_ids");
_Static_assert(offsetof(settings_v1_t, web_pass) == 240, "settings_v1_t: web_pass");
_Static_assert(offsetof(settings_v1_t, cells) == 273, "settings_v1_t: cells");
_Static_assert(offsetof(settings_v1_t, cell_off_mv) == 278, "settings_v1_t: cell_off_mv");
_Static_assert(offsetof(settings_v1_t, default_load_w) == 290, "settings_v1_t: default_load_w");
_Static_assert(offsetof(settings_v1_t, grid_lost_a) == 292, "settings_v1_t: grid_lost_a");
_Static_assert(offsetof(settings_v1_t, current_sign) == 300, "settings_v1_t: current_sign");
// Новые поля легли в выравнивание в конце v1: размеры совпадают, версии различает только поле version
_Static_assert(sizeof(settings_t) == 304, "settings_t изменилась: поднимите SET_VERSION и добавьте перенос");
_Static_assert(offsetof(settings_t, parallel) == 301, "settings_t: parallel");
_Static_assert(offsetof(settings_t, cell_nominal_mv) == 302, "settings_t: cell_nominal_mv");

#define TERMINATE(arr) ((arr)[sizeof(arr) - 1] = 0)

// strlcpy есть не во всех libc на ПК
static void set_str(char *dst, size_t size, const char *src)
{
    size_t len = strlen(src);
    if (len >= size) len = size - 1;
    memcpy(dst, src, len);
    dst[len] = 0;
}

int settings_parse_chats(const char *str, int64_t *out)
{
    int n = 0;
    const char *p = str;
    memset(out, 0, sizeof(int64_t) * SET_MAX_CHATS);
    while (*p && n < SET_MAX_CHATS) {
        while (*p && !(isdigit((unsigned char)*p) || *p == '-')) p++;
        if (!*p) break;
        char *end;
        long long v = strtoll(p, &end, 10);
        if (end == p) { p++; continue; }
        if (v != 0) out[n++] = v;
        p = end;
    }
    return n;
}

void settings_defaults(settings_t *s, bool keep_network)
{
    settings_t old = *s;
    memset(s, 0, sizeof(*s));
    s->magic = SET_MAGIC;
    s->version = SET_VERSION;

    if (keep_network) {
        memcpy(s->device_name, old.device_name, sizeof(s->device_name));
        memcpy(s->wifi_ssid, old.wifi_ssid, sizeof(s->wifi_ssid));
        memcpy(s->wifi_pass, old.wifi_pass, sizeof(s->wifi_pass));
        memcpy(s->tg_token, old.tg_token, sizeof(s->tg_token));
        memcpy(s->chat_ids, old.chat_ids, sizeof(s->chat_ids));
        memcpy(s->web_pass, old.web_pass, sizeof(s->web_pass));
    } else {
        set_str(s->device_name, sizeof(s->device_name), DEF_DEVICE_NAME);
        set_str(s->wifi_ssid, sizeof(s->wifi_ssid), WIFI_SSID);
        set_str(s->wifi_pass, sizeof(s->wifi_pass), WIFI_PASS);
        set_str(s->tg_token, sizeof(s->tg_token), TG_BOT_TOKEN);
        settings_parse_chats(TG_CHAT_IDS, s->chat_ids);
        set_str(s->web_pass, sizeof(s->web_pass), DEF_WEB_PASSWORD);
    }
    TERMINATE(s->web_pass);
    if (strlen(s->web_pass) < 8) set_str(s->web_pass, sizeof(s->web_pass), DEF_WEB_PASSWORD);

    s->cells             = DEF_CELLS;
    s->capacity_ah       = DEF_CAPACITY_AH;
    s->min_soc           = DEF_MIN_SOC;
    s->cell_off_mv       = DEF_CELL_OFF_mV;
    s->cell_on_mv        = DEF_CELL_ON_mV;
    s->cell_force_on_mv  = DEF_CELL_FORCE_ON_mV;
    s->cell_force_off_mv = DEF_CELL_FORCE_OFF_mV;
    s->night_start       = DEF_NIGHT_START_HOUR;
    s->night_end         = DEF_NIGHT_END_HOUR;
    s->reserve_h         = DEF_RESERVE_HOURS;
    s->reserve_hyst_pct  = DEF_RESERVE_HYST_PCT;
    s->default_load_w    = DEF_LOAD_W;
    s->grid_lost_a       = DEF_GRID_LOST_A;
    s->grid_back_a       = DEF_GRID_BACK_A;
    s->current_sign      = DEF_CURRENT_SIGN;
    s->parallel          = DEF_PARALLEL;
    s->cell_nominal_mv   = DEF_CELL_NOMINAL_mV;
}

const char *settings_validate(const settings_t *s)
{
    if (s->cells < 1 || s->cells > SET_MAX_CELLS)          return "Кількість ячейок: 1…64";
    if (s->parallel < 1 || s->parallel > SET_MAX_PARALLEL) return "Паралельних груп: 1…50";
    if (s->cell_nominal_mv < 1000 || s->cell_nominal_mv > 4500) return "Номінал ячейки: 1.000…4.500 В";
    if (s->cell_off_mv < 1000 || s->cell_off_mv > 4500)    return "Поріг вимкнення: 1.000…4.500 В на ячейку";
    if (s->cell_on_mv >= s->cell_off_mv)                   return "Порог включения должен быть ниже порога выключения";
    if (s->cell_force_off_mv > s->cell_on_mv)              return "Аварийное «до» должно быть не выше порога включения";
    if (s->cell_force_on_mv >= s->cell_force_off_mv)       return "Аварийное «включить» должно быть ниже аварийного «до»";
    if (s->cell_force_on_mv < 1000)                        return "Аварійний поріг: від 1.000 В";
    if (s->night_start > 23 || s->night_end > 23)          return "Часы ночного тарифа: 0…23";
    if (s->reserve_h > 48)                                 return "Резерв: 0…48 часов";
    if (s->min_soc > 90)                                   return "Минимальный SOC: 0…90 %";
    if (!isfinite(s->grid_lost_a))                         return "Ток «сеть пропала»: 0…100 А";
    if (!isfinite(s->grid_back_a) || s->grid_back_a < 0)   return "Ток «сеть вернулась»: от 0 А";
    if (s->grid_back_a >= s->grid_lost_a)                  return "Ток «сеть вернулась» должен быть меньше тока «сеть пропала»";
    if (s->grid_lost_a <= 0 || s->grid_lost_a > 100)       return "Ток «сеть пропала»: 0…100 А";
    if (strlen(s->web_pass) < 8)                           return "Пароль веб-страницы — минимум 8 символов";
    for (const char *p = s->tg_token; *p; p++) {
        if (!isalnum((unsigned char)*p) && *p != ':' && *p != '_' && *p != '-')
            return "В токене бота недопустимые символы (лишний пробел?)";
    }
    if (s->wifi_pass[0] && strlen(s->wifi_pass) < 8)       return "Пароль Wi-Fi — минимум 8 символов (или пусто для открытой сети)";
    return NULL;
}

static void migrate_v1(const settings_v1_t *v1, settings_t *out)
{
    memset(out, 0, sizeof(*out));
    out->magic = SET_MAGIC;
    out->version = SET_VERSION;

#define COPY(field) do { \
        _Static_assert(sizeof(out->field) == sizeof(v1->field), "размер поля " #field); \
        memcpy(&out->field, &v1->field, sizeof(out->field)); \
    } while (0)
    COPY(device_name);
    COPY(wifi_ssid);
    COPY(wifi_pass);
    COPY(tg_token);
    COPY(chat_ids);
    COPY(web_pass);
    COPY(cells);
    COPY(capacity_ah);
    COPY(min_soc);
    COPY(cell_off_mv);
    COPY(cell_on_mv);
    COPY(cell_force_on_mv);
    COPY(cell_force_off_mv);
    COPY(night_start);
    COPY(night_end);
    COPY(reserve_h);
    COPY(reserve_hyst_pct);
    COPY(default_load_w);
    COPY(grid_lost_a);
    COPY(grid_back_a);
    COPY(current_sign);
#undef COPY

    out->parallel = DEF_PARALLEL;
    out->cell_nominal_mv = DEF_CELL_NOMINAL_mV;
}

// 1.x принимала отрицательный и нечисловой ток. С таким «сеть вернулась» сеть после отключения не определялась
// до перезагрузки. Исправляем только эти поля: отказ settings_validate() сбросил бы и S, и пороги.
static void repair_grid_currents(settings_t *s)
{
    if (!isfinite(s->grid_lost_a)) {
        s->grid_lost_a = DEF_GRID_LOST_A;
        s->grid_back_a = DEF_GRID_BACK_A;
    } else if (!isfinite(s->grid_back_a) || s->grid_back_a < 0) {
        s->grid_back_a = 0;
    }
}

set_load_t settings_from_blob(const void *blob, size_t size, settings_t *out)
{
    // memcpy вместо приведения указателя: блок может быть не выровнен
    uint32_t head[2] = { 0, 0 };    // magic, version
    if (blob && size >= sizeof(head)) memcpy(head, blob, sizeof(head));

    set_load_t res;
    if (head[0] == SET_MAGIC && head[1] == SET_VERSION && size == sizeof(settings_t)) {
        memcpy(out, blob, sizeof(*out));
        res = SET_LOAD_OK;
    } else if (head[0] == SET_MAGIC && head[1] == 1 && size == sizeof(settings_v1_t)) {
        settings_v1_t v1;
        memcpy(&v1, blob, sizeof(v1));
        migrate_v1(&v1, out);
        res = SET_LOAD_MIGRATED;
    } else {
        settings_defaults(out, false);
        return SET_LOAD_DEFAULTS;
    }

    TERMINATE(out->device_name);
    TERMINATE(out->wifi_ssid);
    TERMINATE(out->wifi_pass);
    TERMINATE(out->tg_token);
    TERMINATE(out->web_pass);
    repair_grid_currents(out);
    return res;
}

float settings_nominal_v(const settings_t *s)
{
    return s->cells * s->cell_nominal_mv / 1000.0f;
}

set_off_check_t settings_check_off(const settings_t *s)
{
    if (s->cell_off_mv < s->cell_nominal_mv)                 return SET_OFF_LOW;
    if (s->cell_off_mv * 100u > s->cell_nominal_mv * 117u)   return SET_OFF_HIGH;
    return SET_OFF_USUAL;
}
