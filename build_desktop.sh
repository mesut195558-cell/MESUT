#!/bin/bash
# Masaüstü test ikilisi (Mesa EGL + GLES3)
set -e
cd "$(dirname "$0")"
# Khronos başlıkları (yoksa GitHub'dan indirilir)
KHR=${KHR_DIR:-/home/claude/ext}
if [ ! -d "$KHR/EGL-Registry/api" ]; then KHR=ext; mkdir -p ext
  [ -d ext/EGL-Registry ] || git clone -q --depth 1 https://github.com/KhronosGroup/EGL-Registry ext/EGL-Registry
  [ -d ext/OpenGL-Registry ] || git clone -q --depth 1 https://github.com/KhronosGroup/OpenGL-Registry ext/OpenGL-Registry
fi
INC="-I$KHR/EGL-Registry/api -I$KHR/OpenGL-Registry/api"
SRCS=$(find src -name "*.cpp" ! -path "src/platform/android*" ! -name "android*.cpp")
mkdir -p build/obj
OBJS=""
for s in $SRCS tests/desktop_tests.cpp; do
  o=build/obj/$(echo $s | tr '/' '_' | sed 's/\.cpp$/.o/')
  if [ ! -f "$o" ] || [ "$s" -nt "$o" ] || [ -n "$(find src -name '*.h' -newer "$o" 2>/dev/null | head -1)" ]; then
    g++ -std=c++17 -O2 -g -Wall -Wno-unused-function -Wno-unused-variable -Wno-missing-field-initializers $INC -c "$s" -o "$o" &
  fi
  OBJS="$OBJS $o"
  while [ $(jobs -r | wc -l) -ge 2 ]; do sleep 0.2; done
done
wait
g++ -o build/saha_desktop $OBJS /usr/lib/x86_64-linux-gnu/libEGL.so.1 /usr/lib/x86_64-linux-gnu/libGLESv2.so.2 -lpthread
echo OK
