#pragma once
// Лог в тестах не нужен, но формат и аргументы компилятор проверяет
#include <stdio.h>
#define STUB_LOG(tag, ...) do { if (0) { printf("%s", tag); printf(__VA_ARGS__); } } while (0)
#define ESP_LOGE(tag, ...) STUB_LOG(tag, __VA_ARGS__)
#define ESP_LOGW(tag, ...) STUB_LOG(tag, __VA_ARGS__)
#define ESP_LOGI(tag, ...) STUB_LOG(tag, __VA_ARGS__)
