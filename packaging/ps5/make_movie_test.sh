#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Synthetic video/audio only; no ROM or copyrighted movie footage.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$here/CUTSCENES"
ffmpeg -hide_banner -loglevel error -y \
    -f lavfi -i 'testsrc2=size=640x360:rate=30:duration=6' \
    -f lavfi -i 'sine=frequency=440:sample_rate=44100:duration=6' \
    -vf "drawbox=x=0:y=0:w=iw:h=70:color=black:t=fill,drawtext=text='CT5 - TESTE DE FILMES':fontcolor=white:fontsize=28:x=(w-tw)/2:y=15" \
    -c:v mpeg1video -q:v 4 -pix_fmt yuv420p -c:a mp2 -b:a 128k -ac 2 \
    -shortest -f mpeg "$here/CUTSCENES/teste.mpg"
