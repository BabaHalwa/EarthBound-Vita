#!/usr/bin/env bash
# User-owned source assets authorized for this project.
set -euo pipefail
cd "$(dirname "$0")/.."
out=${1:-build-earthbound-release/media}
mkdir -p "$out"
sounddir=sound
video=video/earthbound-intro.mp4
[[ -f "$sounddir/menu-music.mp3" ]] || sounddir=release-assets/source/sound
[[ -f "$video" ]] || video=release-assets/source/video/earthbound-intro.mp4
ffmpeg -hide_banner -loglevel error -y -i "$video" -map 0:v:0 -map 0:a:0 -vf "scale=960:544:force_original_aspect_ratio=decrease,pad=960:544:(ow-iw)/2:(oh-ih)/2,setsar=1" -r 30 -c:v libx264 -threads 2 -profile:v baseline -level:v 3.1 -pix_fmt yuv420p -crf 18 -c:a aac -ar 48000 -ac 2 -b:a 160k -movflags +faststart "$out/startup.mp4"
for pair in menu-music:menutheme yes:yes no:no pause:pause yes:confirm; do
  source=${pair%:*}; target=${pair#*:}
  ffmpeg -hide_banner -loglevel error -y -i "$sounddir/$source.mp3" -map 0:a:0 -ar 48000 -ac 2 -c:a pcm_s16le -f s16le "$out/$target.pcm"
done
