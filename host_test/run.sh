#!/bin/sh
# Сборка и запуск хост-тестов из любого каталога
set -e
dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
cmake -S "$dir" -B "$dir/build"
cmake --build "$dir/build"
"$dir/build/tests"
