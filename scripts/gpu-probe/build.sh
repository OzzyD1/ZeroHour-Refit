#!/bin/sh
# Builds the three GPU probe variants with MinGW. Run from any folder.
# Output: gpu_probe_d3d8.exe, gpu_probe_d3d9.exe, gpu_probe_d3d9on12.exe in ./out
set -e
here=$(dirname "$0")
out="${1:-$here/out}"
mkdir -p "$out"
cxx=i686-w64-mingw32-g++
flags="-O2 -Wall -mwindows -static -static-libgcc -static-libstdc++"
$cxx $flags -DPROBE_D3D8     "$here/gpu_probe.cpp" -o "$out/gpu_probe_d3d8.exe"     -ld3d8
$cxx $flags -DPROBE_D3D9     "$here/gpu_probe.cpp" -o "$out/gpu_probe_d3d9.exe"     -ld3d9
$cxx $flags -DPROBE_D3D9ON12 "$here/gpu_probe.cpp" -o "$out/gpu_probe_d3d9on12.exe" -ld3d9
echo "Built in $out"
