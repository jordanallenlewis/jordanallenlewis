#!/bin/bash
# The moving Rushes picture: the opening of the launch film, with the caption bar under it.
#   scripts/rushes-film.sh FILM.mp4 CAPTION.png MASK.png      (ffmpeg, python with pillow; PNGs 1672 px wide)
# The film is on https://youtu.be/UCszLqtZxlY. CAPTION comes from scripts/cards.py, MASK is the rounded outline.
# The loop starts on the name. Its last 0.7 seconds blend into the first 0.7 seconds of the film.
set -e; film=$1 cap=$2 mask=$3 out=$(dirname "$0")/../assets/profile; t=$(mktemp -d)
ffmpeg -nostdin -v error -y -t 7 -i "$film" -filter_complex "[0:v]fps=${FPS:-25},scale=1672:-2:flags=lanczos,setsar=1,split[x][y];[x]trim=0.7:6.6,setpts=PTS-STARTPTS,fps=${FPS:-25}[a];[y]trim=0:0.7,setpts=PTS-STARTPTS,fps=${FPS:-25}[b];[a][b]xfade=transition=fade:duration=0.7:offset=5.2[v]" -map "[v]" -c:v libx264 -crf 8 -preset fast -pix_fmt yuv444p $t/all.mkv
ffmpeg -nostdin -v error -y -i $t/all.mkv -i "$cap" -i "$mask" -filter_complex "[0:v]format=gbrp[v];[1:v]format=gbrp[c];[v][c]vstack[a];[2:v]format=gray[m];[a][m]alphamerge,format=rgba" -c:v png -compression_level 1 $t/%04d.png
# Every frame is stored whole. Storing only the changes leaves old blocks standing in the black hole.
make(){ python3 - $t $1 $2 "$out/$3" ${FPS:-25} <<'P'
import io, sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from PIL import Image
folder, width, quality, out, fps = sys.argv[1], *map(int, sys.argv[2:4]), sys.argv[4], int(sys.argv[5])
def one(f):
    im = Image.open(f)
    if im.width != width: im = im.resize((width, round(im.height * width / im.width)), Image.LANCZOS)
    b = io.BytesIO(); im.save(b, "WEBP", quality=quality, method=5, alpha_quality=100); return im.size, b.getvalue()
frames = list(ThreadPoolExecutor(6).map(one, sorted(Path(folder).glob("*.png"))))
(w, h), _ = frames[0]; n3 = lambda v: v.to_bytes(3, "little"); chunk = lambda k, d: k + len(d).to_bytes(4, "little") + d + b"\0" * (len(d) % 2)
body = chunk(b"VP8X", bytes([0x12, 0, 0, 0]) + n3(w - 1) + n3(h - 1)) + chunk(b"ANIM", bytes(6))
for i, (_, data) in enumerate(frames):  # one whole picture after the other, no blending
    ms = round((i + 1) * 1000 / fps) - round(i * 1000 / fps); at, parts = 12, b""
    while at < len(data):
        size = int.from_bytes(data[at + 4:at + 8], "little"); end = at + 8 + size + size % 2
        if data[at:at + 4] in (b"ALPH", b"VP8 ", b"VP8L"): parts += data[at:end]
        at = end
    body += chunk(b"ANMF", bytes(6) + n3(w - 1) + n3(h - 1) + n3(ms) + bytes([2]) + parts)
Path(out).write_bytes(b"RIFF" + (len(body) + 4).to_bytes(4, "little") + b"WEBP" + body)
P
}
make 1672 ${Q:-42} meet-rushes.webp & make 900 ${QP:-40} meet-rushes-phone.webp & wait; ls -la "$out"/meet-rushes*.webp; rm -r "$t"
