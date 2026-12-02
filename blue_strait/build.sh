#!/usr/bin/env bash
# Blue Strait motor forkunu derler (macOS).
#   blue_strait/build.sh [tools|templates|all] [--arch arm64|universal] [--no-install]
# tools     : editör ikilisi; oyunda yalnız headless araç (import, export, testler) olarak kullanılır.
# templates : oyunla giden motor (template_release + template_debug), macos.zip olarak paketlenir.
# Kurulum: araç ~/.local/godot/blue-strait/godot, şablonlar Godot'nun export_templates/<sürüm>/ klasörüne.
set -euo pipefail
cd "$(dirname "$0")/.."
ROOT="$PWD"

what="${1:-all}"; shift || true
arch="universal"; install=1
while [[ $# -gt 0 ]]; do
    case "$1" in
        --arch) arch="$2"; shift 2 ;;
        --no-install) install=0; shift ;;
        *) echo "bilinmeyen seçenek: $1" >&2; exit 2 ;;
    esac
done
case "$what" in tools|templates|all) ;; *) echo "kullanım: $0 [tools|templates|all] [--arch arm64|universal] [--no-install]" >&2; exit 2 ;; esac

DEPS="$ROOT/bin/build_deps"
MVK="$DEPS/moltenvk/MoltenVK/MoltenVK/static/MoltenVK.xcframework"
JOBS="$(sysctl -n hw.ncpu)"
export BUILD_NAME="blue_strait"

deps() {
    [[ -d "$DEPS/accesskit" ]] || python3 misc/scripts/install_accesskit.py
    [[ -d "$DEPS/angle" ]] || python3 misc/scripts/install_angle.py
    if [[ ! -f "$MVK/macos-arm64_x86_64/libMoltenVK.a" ]]; then
        # Vulkan SDK yükleyicisi lisans onayı ister; MoltenVK'nın kendi sürümü (Apache-2.0) yeterli.
        local tag; tag="$(gh release view --repo KhronosGroup/MoltenVK --json tagName --jq .tagName)"
        mkdir -p "$DEPS/moltenvk"
        gh release download "$tag" --repo KhronosGroup/MoltenVK --pattern MoltenVK-macos.tar --dir "$DEPS/moltenvk" --clobber
        tar -xf "$DEPS/moltenvk/MoltenVK-macos.tar" -C "$DEPS/moltenvk" && rm "$DEPS/moltenvk/MoltenVK-macos.tar"
    fi
}

build() { # target arch [extra scons args]
    local target="$1" a="$2"; shift 2
    echo "== scons target=$target arch=$a $*"
    scons platform=macos arch="$a" target="$target" vulkan_sdk_path="$MVK" -j"$JOBS" "$@"
}

archs() { if [[ "$arch" == universal ]]; then echo arm64 x86_64; else echo "$arch"; fi; }

lipo_or_copy() { # target
    local t="$1"
    if [[ "$arch" == universal ]]; then
        lipo -create "bin/godot.macos.$t.x86_64" "bin/godot.macos.$t.arm64" -output "bin/godot.macos.$t.universal"
    fi
}

template_version() {
    python3 -c 'import version as v; n=f"{v.major}.{v.minor}"+(f".{v.patch}" if v.patch else ""); print(f"{n}.{v.status}{v.module_config}")'
}

deps

if [[ "$what" == tools || "$what" == all ]]; then
    build editor arm64
    if [[ $install == 1 ]]; then
        mkdir -p "$HOME/.local/godot/blue-strait"
        cp -f bin/godot.macos.editor.arm64 "$HOME/.local/godot/blue-strait/godot"
        echo "araç kuruldu: $HOME/.local/godot/blue-strait/godot ($("$HOME/.local/godot/blue-strait/godot" --version))"
    fi
fi

if [[ "$what" == templates || "$what" == all ]]; then
    for a in $(archs); do
        build template_release "$a" production=yes debug_symbols=no
        build template_debug "$a" debug_symbols=no
    done
    lipo_or_copy template_release
    lipo_or_copy template_debug

    pkg="bin/blue_strait_templates"
    rm -rf "$pkg" && mkdir -p "$pkg/macos_template.app/Contents/MacOS"
    cp -R misc/dist/macos_template.app/. "$pkg/macos_template.app/"
    cp "bin/godot.macos.template_release.$arch" "$pkg/macos_template.app/Contents/MacOS/godot_macos_release.$arch"
    cp "bin/godot.macos.template_debug.$arch" "$pkg/macos_template.app/Contents/MacOS/godot_macos_debug.$arch"
    chmod +x "$pkg/macos_template.app/Contents/MacOS/"*
    (cd "$pkg" && rm -f macos.zip && zip -q -r -X macos.zip macos_template.app)

    ver="$(template_version)"
    if [[ $install == 1 ]]; then
        dest="$HOME/Library/Application Support/Godot/export_templates/$ver"
        mkdir -p "$dest"
        cp -f "$pkg/macos.zip" "$dest/macos.zip"
        echo "$ver" > "$dest/version.txt"
        echo "şablonlar kuruldu: $dest"
    fi
fi
