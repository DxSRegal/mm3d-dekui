#!/usr/bin/env bash
set -euo pipefail
export CCACHE_DIR="$PWD/.ccache-windows"
export CCACHE_MAXSIZE=2G
export CCACHE_COMPILERCHECK=content
python -m unittest discover -s tools/mm3d -p 'test_*.py'
cmake -S . -B build-windows -G Ninja \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++ \
  -DCMAKE_C_COMPILER_LAUNCHER=ccache -DCMAKE_CXX_COMPILER_LAUNCHER=ccache \
  -DUSE_SYSTEM_QT=ON -DUSE_SYSTEM_SDL2=ON -DENABLE_LTO=OFF \
  -DENABLE_MM3D_PRESENTATION=ON -DENABLE_MM3D_GAME_FOLDER=ON \
  -DENABLE_QT=ON -DENABLE_VULKAN=ON \
  -DENABLE_LIBRETRO=OFF -DENABLE_ROOM_STANDALONE=OFF \
  -DENABLE_DISCORD_RPC=ON -DENABLE_QT_UPDATE_CHECKER=OFF
cmake --build build-windows --parallel 4
ctest --test-dir build-windows -C Release --output-on-failure
cmake --build build-windows --target bundle --parallel 4
# MSYS2 SDL2 is sdl2-compat, which loads SDL3.dll at runtime; dependency scanning misses it.
cp /ucrt64/bin/SDL3.dll build-windows/bundle/
# MSYS2's Qt has no Windows video backend, only the FFmpeg one that bundling removes.
# Ship it with its libraries so the start screen video can play.
video_plugin=/ucrt64/share/qt6/plugins/multimedia/ffmpegmediaplugin.dll
mkdir -p build-windows/bundle/plugins/multimedia
cp "$video_plugin" build-windows/bundle/plugins/multimedia/
ldd "$video_plugin" | awk '$3 ~ /^\/ucrt64\/bin\// {print $3}' | while read -r dll; do
  [ -e "build-windows/bundle/$(basename "$dll")" ] || cp "$dll" build-windows/bundle/
done
# The player's GIF on the hold bar needs Qt's GIF reader.
mkdir -p build-windows/bundle/plugins/imageformats
cp /ucrt64/share/qt6/plugins/imageformats/qgif.dll build-windows/bundle/plugins/imageformats/
mkdir -p build-windows/bundle/licenses
cp -R /ucrt64/share/licenses/. build-windows/bundle/licenses/
python tools/mm3d/windows_python.py build-windows/python-embed.zip
release_version=$(python tools/mm3d/release_version.py)
package_path="artifacts/Terminai-${release_version}-Windows-x64.zip"
python tools/mm3d/package_windows.py build-windows/bundle "$package_path" --python-archive build-windows/python-embed.zip
python tools/mm3d/windows/smoke_setup.py "$package_path"
ccache -s
