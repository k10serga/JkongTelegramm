#!/usr/bin/env python3
"""Картинки README в стиле SparSIT: docs/img/flash-steps.png и docs/img/social-preview.png (1280×640).

    python3 tools/make_readme_art.py [каталог @fontsource]

Нужны playwright и Chrome (или `playwright install chromium`). Шрифты Cormorant Garamond и Mulish
берутся из npm-пакетов @fontsource/cormorant-garamond и @fontsource/mulish, например
node_modules/@fontsource. Без аргумента используются DejaVu.
"""
import base64
import pathlib
import shutil
import sys

from playwright.sync_api import sync_playwright

IMG = pathlib.Path(__file__).resolve().parent.parent / "docs" / "img"
MIN_FONT_PX = 26

INK, MUTED, BORDER, TINT, TINT2 = "#1b1b1b", "#6b6b6b", "#e6e6e6", "#f3f7f5", "#e5ece9"
TEAL, TEAL_TEXT, WHITE = "#8cada3", "#4a6f66", "#ffffff"
# Все пары «текст, фон», которые встречаются на картинках
TEXT_PAIRS = [(INK, WHITE), (INK, TINT), (INK, TINT2), (MUTED, WHITE), (TEAL_TEXT, WHITE), (TEAL_TEXT, TINT2)]


def luminance(color):
    c = [int(color[i:i + 2], 16) / 255 for i in (1, 3, 5)]
    c = [x / 12.92 if x <= .03928 else ((x + .055) / 1.055) ** 2.4 for x in c]
    return .2126 * c[0] + .7152 * c[1] + .0722 * c[2]


def contrast(a, b):
    la, lb = luminance(a), luminance(b)
    return (max(la, lb) + .05) / (min(la, lb) + .05)


def data_uri(path, mime):
    return f"data:{mime};base64,{base64.b64encode(path.read_bytes()).decode()}"


def font_css(root):
    if root is None:
        return ""
    css = []
    for pkg, family, weight in (("cormorant-garamond", "Cormorant Garamond", 700),
                                ("mulish", "Mulish", 400), ("mulish", "Mulish", 700)):
        for subset, codes in (("latin", "U+0000-02FF,U+2000-22FF"), ("cyrillic", "U+0301,U+0400-045F,U+0490-0491")):
            path = root / pkg / "files" / f"{pkg}-{subset}-{weight}-normal.woff2"
            if not path.is_file():
                sys.exit(f"Нет шрифта {path}")
            css.append(f'@font-face{{font-family:"{family}";font-weight:{weight};unicode-range:{codes};'
                       f'src:url({data_uri(path, "font/woff2")}) format("woff2")}}')
    return "".join(css)


CSS = f"""
*{{box-sizing:border-box;margin:0}}
body{{width:1280px;height:640px;background:{WHITE};color:{INK};padding:28px;
  font:400 26px/1.4 Mulish,"DejaVu Sans",sans-serif}}
.frame{{height:584px;border:1px solid {BORDER};border-top:4px solid {TEAL};padding:34px 44px;position:relative}}
.tag{{display:inline-block;background:{TINT2};color:{TEAL_TEXT};font-weight:700;letter-spacing:2px;padding:4px 14px}}
h1{{font:700 58px/1.1 "Cormorant Garamond","DejaVu Serif",serif;font-variant-numeric:lining-nums;white-space:nowrap}}
.logo{{position:absolute;right:44px;bottom:22px;width:190px}}
.foot{{position:absolute;left:44px;bottom:30px;color:{MUTED}}}
.cards{{display:grid;grid-template-columns:repeat(3,1fr);gap:27px;margin-top:24px}}
.card{{border:1px solid {BORDER};border-top:4px solid {TEAL};padding:22px 24px;height:274px}}
.head{{display:flex;align-items:center;justify-content:space-between;margin-bottom:18px}}
.num{{font:700 58px/1 "Cormorant Garamond","DejaVu Serif",serif;font-variant-numeric:lining-nums;color:{TEAL_TEXT}}}
.icon{{width:72px;height:72px;background:{TEAL}}}
.icon *{{fill:none;stroke:{WHITE};stroke-width:3.5}}
.split{{display:grid;grid-template-columns:61.8fr 38.2fr;column-gap:27px}}
.split h1{{font-size:72px;margin:44px 0 20px}}
.lead{{font-size:33px;line-height:1.4}}
.sub{{margin-top:17px;color:{MUTED}}}
.node{{border:3px solid {TEAL};height:66px;display:flex;align-items:center;justify-content:center;white-space:nowrap}}
.wire{{width:4px;height:44px;background:{TEAL};margin:0 auto}}
.fork{{height:44px;margin:0 25%;border:4px solid {TEAL};border-bottom:0}}
.pair{{display:grid;grid-template-columns:1fr 1fr;gap:17px}}
"""
# DejaVu заметно шире, заголовки приходится уменьшать
FALLBACK_CSS = "h1{font-size:46px}.split h1{font-size:50px}.lead{font-size:28px}"

ICON_BROWSER = '<rect x="13" y="17" width="46" height="38"/><path d="M13 28H59M19 22.5H23M27 22.5H31"/>'
ICON_USB = ('<rect x="12" y="24" width="28" height="24"/><path d="M40 30H54V42H40M46 34V38"/>'
            '<path d="M18 24V17M26 24V17M34 24V17M18 55V48M26 55V48M34 55V48"/>')
ICON_FILE = '<path d="M20 12H42L53 23V60H20ZM42 12V23H53M36.5 30V50M28 42L36.5 50.5L45 42"/>'


def logo():
    return f'<img class="logo" src="{data_uri(IMG / "sparsit-logo.png", "image/png")}">'


def flash_steps():
    steps = ((ICON_BROWSER, "Відкрийте <b>sparsit.com.ua</b> → Прошивка ESP32"),
             (ICON_USB, "Підключіть плату по <b>USB</b> (BOOT + RST, якщо не бачить)"),
             (ICON_FILE, "Виберіть файли з адресами й натисніть <b>Прошити</b>"))
    cards = "".join(f'<div class="card"><div class="head"><span class="num">{n}</span>'
                    f'<svg class="icon" viewBox="0 0 72 72">{icon}</svg></div>{text}</div>'
                    for n, (icon, text) in enumerate(steps, 1))
    return (f'<div class="frame"><span class="tag">ЕНЕРГОНЕЗАЛЕЖНІСТЬ · ПРОШИВКА</span>'
            f'<h1 style="margin-top:18px">Прошивка через браузер за 3 кроки</h1><div class="cards">{cards}</div>'
            f'<div class="foot">Перехід з 1.x: чотири файли, флеш не стирати</div>{logo()}</div>')


def social_preview():
    def node(text, bg=TINT):
        return f'<div class="node" style="background:{bg}">{text}</div>'

    wire = '<div class="wire"></div>'
    nodes = (f'<div style="height:44px"></div>{node("Батарея + JK BMS")}{wire}{node("ESP32-S3", TINT2)}{wire}'
             f'<div class="fork"></div><div class="pair">{node("Реле заряду")}{node("Telegram, веб")}</div>')
    return (f'<div class="frame"><div class="split"><div><span class="tag">ЕНЕРГОНЕЗАЛЕЖНІСТЬ</span>'
            f'<h1>JkongTelegramm 2.0</h1><p class="lead">Контролер заряду домашньої батареї</p>'
            f'<p class="sub">ESP32-S3 · JK BMS · веб і Telegram</p></div><div>{nodes}</div></div>'
            f'<div class="foot">github.com/k10serga/JkongTelegramm</div>{logo()}</div>')


# Проверка вёрстки: мелкий текст, текст за пределами своего блока, наложение на логотип и подпись
CHECK_JS = """(minPx) => {
  const bad = [], hit = (a, b) => a.left < b.right && b.left < a.right && a.top < b.bottom && b.top < a.bottom;
  const fixed = [...document.querySelectorAll('.logo,.foot')];
  for (const e of document.querySelectorAll('.frame,.card,.node,h1,p,.tag'))
    if (e.scrollWidth > e.clientWidth + 1 || e.scrollHeight > e.clientHeight + 8) bad.push('не влезает: ' + e.textContent.slice(0, 40));
  for (const e of document.querySelectorAll('.card,.node')) for (const f of fixed)
    if (hit(e.getBoundingClientRect(), f.getBoundingClientRect())) bad.push('блок под подписью: ' + e.textContent);
  const walk = document.createTreeWalker(document.body, NodeFilter.SHOW_TEXT);
  while (walk.nextNode()) {
    const n = walk.currentNode, size = parseFloat(getComputedStyle(n.parentElement).fontSize);
    if (size < minPx) bad.push(size + ' px: ' + n.data);
    const r = document.createRange(); r.selectNodeContents(n);
    for (const f of fixed) if (!f.contains(n) && hit(r.getBoundingClientRect(), f.getBoundingClientRect())) bad.push('наложение: ' + n.data);
  }
  if (hit(fixed[0].getBoundingClientRect(), fixed[1].getBoundingClientRect())) bad.push('подпись на логотипе');
  return bad;
}"""


def main():
    fonts = pathlib.Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else None
    for fg, bg in TEXT_PAIRS:
        ratio = contrast(fg, bg)
        print(f"контраст {fg} на {bg}: {ratio:.2f}")
        if ratio < 4.5:
            sys.exit("Контраст ниже 4.5:1")
    style = f"<style>{font_css(fonts)}{CSS}{'' if fonts else FALLBACK_CSS}</style>"
    with sync_playwright() as p:
        chrome = shutil.which("google-chrome") or shutil.which("chromium")
        browser = p.chromium.launch(executable_path=chrome) if chrome else p.chromium.launch()
        page = browser.new_page(viewport={"width": 1280, "height": 640})
        for name, body in (("flash-steps", flash_steps()), ("social-preview", social_preview())):
            page.set_content(f'<!doctype html><meta charset="utf-8">{style}{body}')
            page.evaluate("document.fonts.ready.then(() => null)")
            bad = page.evaluate(CHECK_JS, MIN_FONT_PX)
            if bad:
                sys.exit(f"{name}: " + "; ".join(bad))
            page.screenshot(path=str(IMG / f"{name}.png"))
            print(IMG / f"{name}.png")
        browser.close()


if __name__ == "__main__":
    main()
