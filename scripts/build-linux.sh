#!/bin/sh
set -eu
export PATH="$HOME/.blood/bin:$PATH"
root="$(cd "$(dirname "$0")/.." && pwd)"

if [ ! -f "/usr/local/include/webgpu/wgpu.h" ] && [ ! -f "/usr/include/webgpu/wgpu.h" ]; then
    echo "wgpu-native v29 headers not found in /usr/local/include/webgpu."
    echo "Install them with:"
    echo "  sudo cp -r \$HOME/.local/wgpu-native/include/webgpu /usr/local/include/"
    echo "  sudo cp \$HOME/.local/wgpu-native/lib/libwgpu_native.* /usr/local/lib/"
    echo "  sudo ldconfig"
    exit 1
fi

mkdir -p "$root/out"
cd "$root"
blood build --release blody.main -o "$root/out/blody"
echo "Built GPU-enabled binary: $root/out/blody"
