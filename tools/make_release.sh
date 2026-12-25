#!/usr/bin/env bash
# Файлы релиза из готовой сборки. Запуск в окружении ESP-IDF после `idf.py build`:
#   ./tools/make_release.sh
# Результат в build/release/:
#   jkong-<версия>-esp32s3-merged.bin  адрес 0x0, только новая плата: СТИРАЕТ настройки (NVS заполняется 0xFF)
#   jkong-<версия>-upgrade-1.x.zip     четыре файла с адресами в именах, NVS не трогают
#   jkong-<версия>.bin                 только приложение, для обновления по воздуху
set -euo pipefail

root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$root/build" 2>/dev/null || { echo "Ошибка: нет каталога build/. Сначала idf.py build." >&2; exit 1; }
rm -f release/jkong-*       # до проверок: при ошибке не должны остаться файлы прошлого релиза
PY=$(command -v python || command -v python3) || { echo "Ошибка: нет python. Откройте окружение ESP-IDF (export.sh)." >&2; exit 1; }
export PYTHONUTF8=1

"$PY" - <<'PYEOF'
import os, re, shutil, struct, subprocess, sys, zipfile

NVS_START, NVS_END = 0x9000, 0xF000     # настройки 1.x и 2.x: Wi-Fi, токен бота, получатели, профиль
SECTOR = 0x1000                         # флеш стирается секторами, поэтому конец файла округляем вверх
FLASH_SIZE_16MB = 4                     # старший полубайт байта 3 в заголовке образа
UPGRADE = {                             # адрес -> имя в архиве
    0x0:     "0x0-bootloader.bin",
    0x8000:  "0x8000-partitions.bin",
    0xF000:  "0xf000-otadata.bin",
    0x20000: "0x20000-jkong.bin",
}

def die(msg):
    sys.exit("Ошибка: " + msg)

def read(path):
    with open(path, "rb") as f:
        return f.read()

if not os.path.isfile("flash_args"):
    die("нет build/flash_args. Сначала idf.py build.")

files = {}
with open("flash_args", encoding="utf-8") as f:
    for line in f:
        part = line.split()
        if len(part) == 2 and part[0].startswith("0x"):
            files[int(part[0], 16)] = part[1]

if set(files) != set(UPGRADE):
    die("адреса в flash_args не те, что ожидаются: " + ", ".join(hex(a) for a in sorted(files)))
data = {addr: read(path) for addr, path in files.items()}

# Версия — из самого образа (esp_app_desc_t сразу за заголовками образа и сегмента): сборка могла устареть
APP_DESC = 0x20
app_bin = data[0x20000]
if app_bin[APP_DESC:APP_DESC + 4] != struct.pack("<I", 0xABCD5432):
    die("в образе приложения нет описания с версией")
ver = app_bin[APP_DESC + 16:APP_DESC + 48].split(b"\0")[0].decode("utf-8", "replace")
with open("../CMakeLists.txt", encoding="utf-8") as f:
    m = re.search(r'^\s*set\(PROJECT_VER\s+"([^"]+)"\)', f.read(), re.M)
if not m:
    die("в CMakeLists.txt не найдена PROJECT_VER")
if ver != m[1]:
    die(f"собрана версия {ver}, а в CMakeLists.txt {m[1]}. Выполните idf.py build.")

# Главная проверка: ни один файл перехода не должен задеть настройки
print(f"Файлы перехода с 1.x (NVS {NVS_START:#x}…{NVS_END:#x} не трогаем):")
for addr in sorted(files):
    end = addr + (len(data[addr]) + SECTOR - 1) // SECTOR * SECTOR
    print(f"  {UPGRADE[addr]:<24} {addr:#08x}…{end:#08x}  {len(data[addr])} байт")
    if addr < NVS_END and end > NVS_START:
        die(f"{files[addr]} ({addr:#x}…{end:#x}) перекрывает NVS — настройки были бы стёрты")

# Новая таблица обязана оставить nvs на месте, иначе настройки уцелеют, но прошивка их не найдёт
table = data[0x8000]
nvs = [struct.unpack_from("<II", table, i + 4) for i in range(0, len(table) - 31, 32)
       if table[i:i + 4] == b"\xaa\x50\x01\x02"]
if nvs != [(NVS_START, NVS_END - NVS_START)]:
    die("в таблице разделов nvs не на 0x9000 размером 0x6000")

if data[0x0][0] != 0xE9 or data[0x0][3] >> 4 != FLASH_SIZE_16MB:
    die("загрузчик собран не под флеш 16 МБ. Удалите sdkconfig и build/ и соберите заново.")

os.makedirs("release", exist_ok=True)
merged = f"release/jkong-{ver}-esp32s3-merged.bin"
upgrade = f"release/jkong-{ver}-upgrade-1.x.zip"
app = f"release/jkong-{ver}.bin"

subprocess.run([sys.executable, "-m", "esptool", "--chip", "esp32s3", "merge_bin", "-o", merged,
                "--flash_mode", "dio", "--flash_size", "16MB", "@flash_args"], check=True)
with zipfile.ZipFile(upgrade, "w", zipfile.ZIP_DEFLATED) as z:
    for addr in sorted(files):
        z.writestr(UPGRADE[addr], data[addr])
shutil.copyfile(files[0x20000], app)

print("\nГотово, build/release/:")
for path, note in ((merged, "новая плата, адрес 0x0, СТИРАЕТ настройки"),
                   (upgrade, "переход с 1.x, настройки остаются"),
                   (app, "обновление по воздуху")):
    print(f"  {os.path.basename(path):<44} {os.path.getsize(path):>9} байт  {note}")

if os.path.exists("../main/secrets.h"):
    print("\nВнимание: есть main/secrets.h, ваши Wi-Fi и токен вшиты в эти файлы. Не публикуйте их.")
PYEOF
