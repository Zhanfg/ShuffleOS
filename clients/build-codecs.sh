#!/usr/bin/env bash
set -euo pipefail
platform="$1"
prefix="$2"
mkdir -p "$prefix"
prefix="$(cd "$prefix" && pwd -P)"
work="$prefix/../codec-sources-$platform"
mkdir -p "$work/ffmpeg"
cd "$work"
ffsha=239f2c733de417201d7ad3b3b8b0d9b63285b2b1
if [ ! -d ffmpeg/.git ]; then
  git -C ffmpeg init
  git -C ffmpeg fetch --depth=1 https://github.com/FFmpeg/FFmpeg.git "$ffsha"
  git -C ffmpeg checkout --detach FETCH_HEAD
fi
test "$(git -C ffmpeg rev-parse HEAD)" = "$ffsha"
curl -fsSL --retry 3 https://downloads.xiph.org/releases/opus/opus-1.5.2.tar.gz -o opus.tar.gz
echo '65c1d2f78b9f2fb20082c38cbe47c951ad5839345876e46941612ee87f9a7ce1  opus.tar.gz' | sha256sum -c -
tar -xf opus.tar.gz
opts=()
ffopts=()
case "$platform" in
linux) ;;
windows)
  ffopts+=(--target-os=mingw32 --arch=x86_64)
  ;;
android)
  : "${ANDROID_NDK_HOME:?NDK required}"
  bin="$ANDROID_NDK_HOME/toolchains/llvm/prebuilt/linux-x86_64/bin"
  export CC="$bin/aarch64-linux-android26-clang" CXX="$bin/aarch64-linux-android26-clang++"
  export AR="$bin/llvm-ar" RANLIB="$bin/llvm-ranlib" NM="$bin/llvm-nm" STRIP="$bin/llvm-strip"
  opts+=(--host=aarch64-linux-android)
  ffopts+=(--arch=aarch64 --target-os=android --enable-cross-compile --cc="$CC" --cxx="$CXX" --ar="$AR" --ranlib="$RANLIB" --nm="$NM" --strip="$STRIP")
  ;;
*) exit 2;;
esac
(cd opus-1.5.2
 CFLAGS="-O2 -fPIC" ./configure "${opts[@]}" --prefix="$prefix" --disable-shared --enable-static --disable-extra-programs --disable-doc --disable-rtcd --disable-intrinsics
 make -j2
 make install)
export PKG_CONFIG_PATH="$prefix/lib/pkgconfig"
export PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig"
(cd ffmpeg
 ./configure "${ffopts[@]}" --prefix="$prefix" --disable-everything --disable-autodetect --disable-programs --disable-doc --disable-network --disable-debug --disable-shared --enable-static --enable-pic --disable-asm --disable-avdevice --disable-avfilter --disable-swscale --disable-postproc --disable-iconv --disable-pthreads --disable-w32threads --disable-os2threads --enable-avformat --enable-avcodec --enable-swresample --enable-protocol=file --enable-demuxer=wav,aiff,flac,mp3,mov,aac,ogg,asf,ape --enable-decoder=pcm_s8,pcm_u8,pcm_s16le,pcm_s16be,pcm_s24le,pcm_s24be,pcm_s32le,pcm_s32be,pcm_f32le,pcm_f64le,mp3,flac,aac,alac,opus,vorbis,wmav1,wmav2,ape --enable-parser=aac,mpegaudio,flac,vorbis,opus --enable-libopus --enable-encoder=libopus --enable-muxer=opus --pkg-config-flags=--static --extra-cflags="-O2 -I$prefix/include" --extra-ldflags="-L$prefix/lib"
 make -j2
 make install)
mkdir -p "$prefix/licenses"
cp ffmpeg/COPYING.LGPLv2.1 "$prefix/licenses/FFmpeg-LGPL-2.1.txt"
cp ffmpeg/LICENSE.md "$prefix/licenses/FFmpeg-LICENSE.md"
cp opus-1.5.2/COPYING "$prefix/licenses/Opus-COPYING.txt"
