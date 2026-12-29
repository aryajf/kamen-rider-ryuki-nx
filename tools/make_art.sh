#!/usr/bin/env bash
# assets/*.png -> assets/menu/* (ditanam di NRO) dan switch/icon.jpg. Perlu ImageMagick 6.
set -euo pipefail
export PATH=/usr/bin:/bin
cd "$(dirname "$0")/.."
o=assets/menu; ref=assets/main-menu-reference.png; t=$(mktemp -d); trap 'rm -rf "$t"' EXIT
mkdir -p $o

# Latar menu: gambar asli, digelapkan di kiri untuk logo dan tombol, lalu logo.
convert -size 1080x1100 gradient:'rgba(4,2,4,0.93)'-'rgba(4,2,4,0)' -rotate -90 "$t/shade.png"
convert assets/main-menu.png -resize '1920x1080!' \
    "$t/shade.png" -gravity northwest -geometry +0+0 -composite \
    \( -size 1920x1080 xc:none -fill 'rgba(6,4,6,0.90)' -draw 'polygon 0,0 505,0 440,62 0,62' \
       -fill '#D01018' -draw 'polygon 0,62 378,62 440,0 452,0 386,67 0,67' \
       -draw 'polygon 408,62 470,0 496,0 434,62' \
       -fill '#B80C14' -draw 'polygon 0,990 160,1030 735,1016 170,1048 0,1040' \
       -draw 'polygon 1390,1080 1660,1010 1920,955 1920,968 1668,1022 1440,1080' \
       -fill '#7A080E' -draw 'polygon 1560,1080 1700,1036 1920,990 1920,1006 1710,1050 1610,1080' \) -composite \
    \( assets/logo-main-menu.png -resize 975x \) -gravity northwest -geometry +48+80 -composite \
    -strip -interlace none -sampling-factor 1x1 -quality 92 $o/background.jpg
convert assets/splashscreen.png -resize '1920x1080!' -strip -interlace none -sampling-factor 1x1 -quality 92 $o/splash.jpg
convert assets/cover-art.png -resize '256x256!' -strip -interlace none -quality 92 switch/icon.jpg

# Ikon tombol: gambar putih/abu di contoh menu, kecerahannya menjadi topeng.
icon() { convert $ref -crop "$2" +repage -channel G -separate -level "$3" -resize 'x84' "$t/icon$1.png"; }
icon 0 106x84+57+479 '45%,92%'; icon 1 66x62+68+588 '34%,72%'; icon 2 64x58+67+682 '34%,72%'; icon 3 62x58+66+769 '34%,72%'

# Tombol digambar 3x lalu diperkecil, supaya tepinya halus. Kanvas 800x150.
label=("START GAME" "SETTINGS" "UPDATE GAME" "EXIT GAME")
for i in 0 1 2 3; do
    convert "$t/icon$i.png" -background white -alpha copy -fill white -colorize 100 -resize 'x66' "$t/i.png"
    # tidak dipilih: hitam, tepi abu
    convert -size 2400x450 xc:none -fill 'rgba(12,12,15,0.90)' -stroke '#9A9AA2' -strokewidth 7 \
        -draw 'polygon 180,90 2010,108 1830,345 60,345' -stroke none -fill 'rgba(255,255,255,0.07)' \
        -draw 'polygon 184,96 2002,114 1916,220 124,220' -fill '#6E6E76' -draw 'polygon 60,345 470,345 440,356 52,356' \
        -resize 800x150 "$t/n.png"
    convert "$t/n.png" \( "$t/i.png" -fill '#C6C6CC' -colorize 100 \) -gravity northwest -geometry +84+40 -composite \
        -font $o/font.ttf -pointsize 52 -fill black -annotate +214+101 "${label[$i]}" -gravity northwest \
        "$t/n1.png"
    convert "$t/n.png" \( "$t/i.png" -fill '#C6C6CC' -colorize 100 \) -gravity northwest -geometry +84+40 -composite \
        -font $o/font.ttf -pointsize 52 -gravity northwest -fill 'rgba(0,0,0,0.8)' -annotate +213+48 "${label[$i]}" \
        -fill '#E6E6EA' -annotate +210+44 "${label[$i]}" PNG32:$o/btn$i.png
    # dipilih: merah menyala, panah ganda
    convert -size 2400x450 xc:none -fill '#FF1A20' -draw 'polygon 160,70 2170,95 2290,215 2170,365 40,365' -blur 0x36 "$t/glow.png"
    convert -size 2400x450 gradient:'#FF2A30'-'#8C0208' \( -size 2400x450 xc:black -fill white \
        -draw 'polygon 160,70 2170,95 2290,215 2170,365 40,365' \) -alpha off -compose CopyOpacity -composite "$t/body.png"
    convert "$t/glow.png" "$t/body.png" -compose over -composite -fill none -stroke '#FFC8C8' -strokewidth 7 \
        -draw 'polygon 160,70 2170,95 2290,215 2170,365 40,365' -stroke none -fill 'rgba(255,255,255,0.16)' \
        -draw 'polygon 168,78 2162,102 2230,170 110,170' -fill '#FF8A8A' \
        -draw 'polygon 1910,150 1960,150 2020,222 1960,295 1910,295 1970,222' \
        -draw 'polygon 2010,150 2060,150 2120,222 2060,295 2010,295 2070,222' -resize 800x150 "$t/s.png"
    convert "$t/s.png" "$t/i.png" -gravity northwest -geometry +84+40 -compose over -composite \
        -font $o/font.ttf -pointsize 58 -gravity northwest -fill 'rgba(60,0,0,0.85)' -annotate +219+44 "${label[$i]}" \
        -fill white -annotate +216+40 "${label[$i]}" PNG32:$o/btn${i}s.png
done

# Musik menu: dikeraskan 9 dB dengan pembatas puncak (sumbernya pelan), dan hening di awal dan akhir dibuang supaya pengulangannya tidak berjeda.
KRR_TREE="${KRR_TREE:-$HOME/nx/ryuki-nx}"; bash tools/get_ffmpeg.sh
ff="$KRR_TREE/ffmpeg/root/usr"; l="$ff/lib/x86_64-linux-gnu"
trim='silenceremove=start_periods=1:start_threshold=-50dB,areverse'
LD_LIBRARY_PATH="$l:$l/blas:$l/lapack:$l/pulseaudio" "$ff/bin/ffmpeg" -v error -y -i assets/main-menu.mp3 -map_metadata -1 \
    -af "$trim,$trim,volume=9dB,alimiter=limit=0.93:level=0" -c:a libmp3lame -b:a 160k -write_xing 0 -id3v2_version 0 $o/music.mp3
ls -la $o switch/icon.jpg
