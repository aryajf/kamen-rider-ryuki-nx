#!/usr/bin/env bash
# Frame video yang sudah dibesarkan -> <pohon>/hd/video.pak. Urutan lengkap: tools/upscale/README.md.
#   tools/make_video.sh <folder frame hasil Real-ESRGAN> <folder extract (hash.txt)>
set -euo pipefail
here="$(cd "$(dirname "$0")/.." && pwd)"; export KRR_TREE="${KRR_TREE:-$HOME/nx/ryuki-nx}"
bash "$here/tools/get_ffmpeg.sh"
ff="$KRR_TREE/ffmpeg/root/usr"; l="$ff/lib/x86_64-linux-gnu"; out="$KRR_TREE/hd"; mkdir -p "$out"
first=("$1"/f00000.*); ext="${first[0]##*.}"
# Tanpa B-frame dan CABAC, supaya ringan di CPU Switch; rentang penuh BT.601 sesuai krr_fmv.c.
LD_LIBRARY_PATH="$l:$l/blas:$l/lapack:$l/pulseaudio" nice "$ff/bin/ffmpeg" -v error -y -framerate 30 -i "$1/f%05d.$ext" \
    -vf "scale=1280:720:out_color_matrix=bt601:out_range=pc,format=yuvj420p" -an -c:v libx264 -preset slow -crf 23 \
    -tune fastdecode -bf 0 -g 30 -sc_threshold 40 -maxrate 6M -bufsize 6M -x264-params aud=1:repeat-headers=1 -f h264 "$out/video.h264"
python3 "$here/tools/upscale/video.py" pack "$2" "$out/video.h264" "$out/video.pak"
rm "$out/video.h264"
