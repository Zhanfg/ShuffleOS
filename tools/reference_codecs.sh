#!/usr/bin/env bash
set -euo pipefail
mkdir -p build/reference
cd build/reference
ref=../ffmpeg/ffmpeg
ffmpeg -v error -y -f lavfi -i 'sine=frequency=997:sample_rate=44100:duration=1' -ac 2 -c:a aac aac.m4a
ffmpeg -v error -y -f lavfi -i 'sine=frequency=997:sample_rate=44100:duration=1' -ac 2 -c:a aac -f adts aac.aac
ffmpeg -v error -y -f lavfi -i 'sine=frequency=997:sample_rate=44100:duration=1' -ac 2 -c:a alac alac.m4a
ffmpeg -v error -y -f lavfi -i 'sine=frequency=997:sample_rate=44100:duration=1' -ac 2 -c:a libvorbis vorbis.ogg
ffmpeg -v error -y -f lavfi -i 'sine=frequency=997:sample_rate=44100:duration=1' -ac 2 -c:a wmav2 wma.wma
curl -fsSL --max-time 60 https://fate-suite.ffmpeg.org/lossless-audio/luckynight-mac380-c2000.ape -o sample.ape
: > report.txt
for file in aac.m4a aac.aac alac.m4a vorbis.ogg wma.wma sample.ape; do
  # FATE APE samples are trimmed; compare a complete initial frame range.
  extra=()
  if [[ "$file" == sample.ape ]]; then extra=(-t 1); fi
  ffmpeg -v error -y -i "$file" "${extra[@]}" -map 0:a:0 -c:a pcm_s16le -f s16le host.pcm
  qemu-arm -cpu cortex-a15 "$ref" -v error -y -i "$file" "${extra[@]}" -map 0:a:0 -c:a pcm_s16le -f s16le arm.pcm
  test -s arm.pcm
  if [[ "$file" == alac.m4a || "$file" == sample.ape ]]; then
    cmp host.pcm arm.pcm
  else
    python3 ../../tests/compare_pcm.py arm.pcm host.pcm 44100 2 | tee -a report.txt
  fi
  printf '%s: ARM reference decoded %s PCM bytes\n' "$file" "$(wc -c < arm.pcm)" | tee -a report.txt
done
