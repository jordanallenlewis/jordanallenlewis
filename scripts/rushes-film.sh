#!/bin/bash
# The moving Rushes picture: five moments of the launch film, with the caption bar under them.
#   scripts/rushes-film.sh FILM.mp4 CAPTION.png MASK.png      (ffmpeg with libwebp; PNGs 1672 px wide)
# The film is on https://youtu.be/UCszLqtZxlY. CAPTION comes from scripts/cards.py, MASK is the rounded outline.
set -e; film=$1 cap=$2 mask=$3 out=$(dirname "$0")/../assets/profile; t=$(mktemp -d); i=0
for s in "0.80 1.20" "47.60 3.40" "57.00 1.55" "59.05 2.15" "0.00 0.80"; do set -- $s  # ends where it begins
  ffmpeg -nostdin -v error -y -ss $1 -t $2 -i "$film" -vf "fps=25,scale=1672:-2:flags=lanczos,setsar=1" -c:v libx264 -crf 8 -preset fast -pix_fmt yuv444p $t/$i.mkv & i=$((i+1)); done; wait
for k in 0 1 2 3 4; do echo "file '$t/$k.mkv'"; done > $t/list
make(){ # width height quality file
  ffmpeg -nostdin -v error -y -f concat -safe 0 -i $t/list -i "$cap" -i "$mask" -filter_complex "[0:v]format=gbrp[v];[1:v]format=gbrp[c];[v][c]vstack[a];[2:v]format=gray[m];[a][m]alphamerge,scale=$1:-2:flags=lanczos,format=yuva420p" -c:v libwebp_anim -quality $2 -compression_level 4 -loop 0 "$out/$3"; }
make 1672 ${Q:-52} card-rushes.webp & make 900 ${QP:-50} card-rushes-phone.webp & wait; ls -la "$out"/card-rushes*.webp; rm -r "$t"
