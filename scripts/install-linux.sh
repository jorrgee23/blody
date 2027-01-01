#!/bin/sh
set -eu

root="$(cd "$(dirname "$0")/.." && pwd)"
bin_dir="$HOME/.local/bin"
apps_dir="$HOME/.local/share/applications"
icon_root="$HOME/.local/share/icons/hicolor"
logo_src="$root/assets/logo.png"

build_first=0
if [ "${1:-}" = "--build" ] || [ ! -x "$root/out/blody" ]; then
    build_first=1
fi

if [ "$build_first" -eq 1 ]; then
    "$root/scripts/build-linux.sh"
fi

if [ ! -f "$logo_src" ]; then
    echo "Logo not found: $logo_src" >&2
    exit 1
fi

mkdir -p "$bin_dir" "$apps_dir"
install -m 755 "$root/out/blody" "$bin_dir/blody"

for size in 128 256 512; do
    dest_dir="$icon_root/${size}x${size}/apps"
    dest="$dest_dir/blody.png"
    mkdir -p "$dest_dir"
    if command -v python3 >/dev/null 2>&1 && python3 -c "import PIL.Image" >/dev/null 2>&1; then
        python3 - "$logo_src" "$dest" "$size" <<'PY'
import sys
from PIL import Image

src, dst, sz = sys.argv[1], sys.argv[2], int(sys.argv[3])
img = Image.open(src).convert("RGBA")
img = img.resize((sz, sz), Image.Resampling.LANCZOS)
img.save(dst, "PNG")
PY
    else
        cp "$logo_src" "$dest"
    fi
done

sed "s|^Exec=.*|Exec=$bin_dir/blody|" "$root/packaging/linux/blody.desktop" > "$apps_dir/blody.desktop"
chmod 644 "$apps_dir/blody.desktop"

if command -v gtk-update-icon-cache >/dev/null 2>&1; then
    gtk-update-icon-cache -f -t "$icon_root" >/dev/null 2>&1 || true
fi
if command -v update-desktop-database >/dev/null 2>&1; then
    update-desktop-database "$apps_dir" >/dev/null 2>&1 || true
fi

echo "Installed Blody binary to $bin_dir/blody"
echo "Installed Blody desktop entry to $apps_dir/blody.desktop"
echo "Installed Blody icons (128x128, 256x256, 512x512) under $icon_root"
