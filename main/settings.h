#pragma once
/*
 * Настройки, которые меняются с веб-страницы. Хранятся в NVS одним блоком.
 * Во время работы только читаются: сохранение новых настроек -> перезагрузка.
 */
#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"
#include "settings_logic.h"

void              settings_init(void);
const settings_t *settings(void);
esp_err_t         settings_save(const settings_t *s);
bool              settings_chat_allowed(int64_t id);

// Пороги в мВ на весь пакет
static inline uint32_t set_pack_mv(uint16_t cell_mv) { return (uint32_t)cell_mv * settings()->cells; }
