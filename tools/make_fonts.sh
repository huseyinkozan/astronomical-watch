#!/bin/sh
# Generates the LVGL fonts in main/fonts/ from JetBrains Mono (tools/fonts/, SIL Open Font
# License): Regular 14, 16, 18 (the cycle page's small notes), 26 and 48 px with ASCII, the degree sign, the Turkish letters (a monospaced
# font, so that numbers line up in columns) and the calculator's signs (² ± × ÷ π ↔ √ ⌫ …), and the large digits of the watch faces (Light 110
# and 90, 64 for the arc templates, 80 for their wide layout and 189 for Two lines: only 0-9, the colon and the dash of "--:--" without a valid
# time), and the analog dial's own characters (dial_26, dial_22, dial_36: Arabic digits, zodiac signs, small and large numerals; Noto Sans
# Arabic and Symbols, tools/fonts/OFL-Noto.txt). Needs Node.js: npx fetches lv_font_conv.
set -e
cd "$(dirname "$0")/.."
font=tools/fonts/JetBrainsMono-Regular.ttf
range=0x20-0x7E,0xB0-0xB3,0xB5,0xC7,0xD6,0xD7,0xDC,0xE7,0xF6,0xF7,0xFC,0x11E-0x11F,0x130-0x131,0x15E-0x15F,0x3C0,0x2026,0x2194,0x221A,0x232B
mkdir -p main/fonts
for size in 14 16 18 26 48; do
    npx -y lv_font_conv@1.5.3 --font "$font" --range "$range" --size "$size" --bpp 4 --no-compress \
        --format lvgl --lv-include lvgl.h --lv-font-name "jetbrains_mono_$size" \
        -o "main/fonts/jetbrains_mono_$size.c"
done
for spec in Light:189 Light:110 Light:90 Light:80 Light:64; do
    weight=${spec%%:*}
    size=${spec##*:}
    digits=0x2D,0x30-0x3A
    # A to F for the time in base 16.
    [ "$size" = 110 ] && digits=$digits,0x41-0x46
    name=jetbrains_mono_$(echo "$weight" | tr 'A-Z' 'a-z')_$size
    npx -y lv_font_conv@1.5.3 --font "tools/fonts/JetBrainsMono-$weight.ttf" --range "$digits" --size "$size" \
        --bpp 4 --no-compress --format lvgl --lv-include lvgl.h --lv-font-name "$name" -o "main/fonts/$name.c"
done
# The twelve animals of the Japanese hours: a subset of Noto Sans CJK JP (pyftsubset NotoSansCJK-Regular.ttc --font-number=0).
animals=0x536F,0x8FB0,0x5DF3,0x5348,0x672A,0x7533,0x9149,0x620C,0x4EA5,0x5B50,0x4E11,0x5BC5
arabic="--font tools/fonts/NotoSansArabic-Regular.ttf --range 0x660-0x669"
npx -y lv_font_conv@1.5.3 $arabic --font tools/fonts/NotoSansSymbols-Regular.ttf --range 0x218A-0x218B,0x2648-0x2653 \
    --font tools/fonts/NotoSansCJK-Animals.otf --range "$animals" --size 26 --bpp 4 --no-compress \
    --format lvgl --lv-include lvgl.h --lv-font-name dial_26 -o main/fonts/dial_26.c
npx -y lv_font_conv@1.5.3 --font "$font" --range 0x30-0x39,0x49,0x56,0x58 $arabic --size 22 --bpp 4 --no-compress \
    --format lvgl --lv-include lvgl.h --lv-font-name dial_22 -o main/fonts/dial_22.c
npx -y lv_font_conv@1.5.3 --font "$font" --range 0x30-0x3A,0x41-0x42 $arabic \
    --font tools/fonts/NotoSansSymbols-Regular.ttf --range 0x218A-0x218B --size 36 --bpp 4 --no-compress \
    --format lvgl --lv-include lvgl.h --lv-font-name dial_36 -o main/fonts/dial_36.c
