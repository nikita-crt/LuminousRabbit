#!/usr/bin/env bash
set -euo pipefail

# Builds LuminousRabbit-x86_64.AppImage (engine only, ZERO copyrighted game assets).
# Usage: packaging/appimage/build.sh [OUT_DIR]

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
OUT_DIR="${1:-$ROOT/dist_linux}"
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT

APPDIR="$WORK/AppDir"
BIN="$APPDIR/usr/bin/LuminousRabbit"
LIBDIR="$APPDIR/usr/lib"
mkdir -p "$APPDIR/usr/bin" "$LIBDIR" "$OUT_DIR"

echo "==> Compiling LuminousRabbit (Linux x86_64)..."
CXX="${CXX:-g++}"
read -r -a SDL_CFLAGS <<< "$(pkg-config --cflags sdl2 SDL2_ttf SDL2_image SDL2_mixer)"
read -r -a SDL_LIBS <<< "$(pkg-config --libs sdl2 SDL2_ttf SDL2_image SDL2_mixer)"

"$CXX" -std=c++17 -O2 -Wall -Wextra \
  "$ROOT/src/main.cpp" \
  "$ROOT/src/museum.cpp" \
  "$ROOT/src/music_player.cpp" \
  "$ROOT/src/pak_archive.cpp" \
  "$ROOT/src/soft_ui.cpp" \
  "$ROOT/src/theme.cpp" \
  "$ROOT/src/vn_engine.cpp" \
  "${SDL_CFLAGS[@]}" "${SDL_LIBS[@]}" \
  -o "$BIN"
strip --strip-unneeded "$BIN" || true

# Exclude host core runtime, GPU/display drivers, and audio server libraries so
# the AppImage works across Ubuntu, Fedora, Arch, SteamOS, etc.
should_exclude() {
  local name
  name="$(basename "$1")"
  case "$name" in
    linux-vdso.so*|ld-linux*.so*) return 0 ;;
    libc.so.*|libm.so.*|libpthread.so.*|libdl.so.*|librt.so.*|libresolv.so.*|libutil.so.*) return 0 ;;
    libstdc++.so.*|libgcc_s.so.*) return 0 ;;
    libz.so.*|libexpat.so.*|libuuid.so.*|libmount.so.*|libblkid.so.*|libselinux.so.*) return 0 ;;
    libGL*.so*|libEGL*.so*|libGLES*.so*|libOpenGL.so.*|libGLdispatch.so.*|libGLX*.so*) return 0 ;;
    libdrm*.so*|libgbm.so.*|libvulkan.so.*|libcuda*.so*|libnvidia*.so*) return 0 ;;
    libX11*.so*|libXau.so.*|libXdmcp.so.*|libXext.so.*|libXfixes.so.*|libXi.so.*|libXrandr.so.*|libXrender.so.*|libXcursor.so.*|libXss.so.*|libXinerama.so.*|libxcb*.so*) return 0 ;;
    libwayland-*.so*|libxkbcommon*.so*|libdecor*.so*) return 0 ;;
    libasound.so.*|libpulse*.so*|libpipewire*.so*|libjack*.so*|libsndio.so.*) return 0 ;;
    libdbus-1.so.*|libsystemd.so.*|libudev.so.*|libcap.so.*|libgcrypt.so.*|libgpg-error.so.*|liblz4.so.*|liblzma.so.*|libzstd.so.*) return 0 ;;
    libfontconfig.so.*|libfribidi.so.*|libgmp.so.*|libnettle.so.*|libhogweed.so.*|libgnutls.so.*|libp11-kit.so.*|libtasn1.so.*|libffi.so.*|libcom_err.so.*|libkrb5*.so*|libk5crypto.so.*|libkeyutils.so.*) return 0 ;;
    libglib-2.0.so.*|libgobject-2.0.so.*|libgmodule-2.0.so.*|libgio-2.0.so.*|libpcre*.so*) return 0 ;;
    libasyncns.so.*|libapparmor.so.*|libwrap.so.*|libnsl.so.*|libnss_*.so*|libbsd.so.*|libmd.so.*) return 0 ;;
    libusb-*.so*|libiconv.so.*|libintl.so.*) return 0 ;;
    libtinfo.so.*|libncurses*.so*|libreadline.so.*) return 0 ;;
    libattr.so.*|libacl.so.*|libaudit.so.*|libbz2.so.*|libpng16.so.*) return 1 ;;
    *) return 1 ;;
  esac
}

echo "==> Bundling SDL2 & codec shared libraries..."
declare -A SEEN=()
queue=("$BIN")
while ((${#queue[@]} > 0)); do
  cur="${queue[0]}"
  queue=("${queue[@]:1}")
  while IFS= read -r lib; do
    [[ -z "$lib" || ! -f "$lib" ]] && continue
    base="$(basename "$lib")"
    [[ -n "${SEEN[$base]:-}" ]] && continue
    SEEN["$base"]=1
    if should_exclude "$base"; then
      continue
    fi
    cp -L "$lib" "$LIBDIR/$base"
    chmod u+w "$LIBDIR/$base"
    queue+=("$LIBDIR/$base")
  done < <(ldd "$cur" 2>/dev/null | awk '/=> \// {print $3}')
done
echo "    Bundled $(find "$LIBDIR" -maxdepth 1 -type f | wc -l) libraries."

cat > "$APPDIR/AppRun" <<'EOF'
#!/bin/sh
HERE="$(dirname "$(readlink -f "$0")")"
export LD_LIBRARY_PATH="$HERE/usr/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
exec "$HERE/usr/bin/LuminousRabbit" "$@"
EOF
chmod +x "$APPDIR/AppRun"

cat > "$APPDIR/LuminousRabbit.desktop" <<'EOF'
[Desktop Entry]
Type=Application
Name=Luminous Rabbit
Comment=PSP/PC Visual Novel Launcher & Digital Museum (bring your own game data)
Exec=LuminousRabbit
Icon=luminousrabbit
Categories=Game;
Terminal=false
EOF

cp "$ROOT/assets/logo_120.png" "$APPDIR/luminousrabbit.png"
cp "$ROOT/assets/logo_120.png" "$APPDIR/.DirIcon"

APPIMAGETOOL="${APPIMAGETOOL:-}"
if [[ -z "$APPIMAGETOOL" ]]; then
  if command -v appimagetool >/dev/null 2>&1; then
    APPIMAGETOOL="$(command -v appimagetool)"
  else
    APPIMAGETOOL="$WORK/appimagetool"
    echo "==> Downloading appimagetool 1.9.1..."
    curl -fsSLo "$APPIMAGETOOL" \
      "https://github.com/AppImage/appimagetool/releases/download/1.9.1/appimagetool-x86_64.AppImage"
    chmod +x "$APPIMAGETOOL"
  fi
fi

OUT_APPIMAGE="$OUT_DIR/LuminousRabbit-x86_64.AppImage"
echo "==> Packaging $OUT_APPIMAGE..."
ARCH=x86_64 APPIMAGE_EXTRACT_AND_RUN=1 "$APPIMAGETOOL" "$APPDIR" "$OUT_APPIMAGE"
chmod +x "$OUT_APPIMAGE"
ls -lh "$OUT_APPIMAGE"
