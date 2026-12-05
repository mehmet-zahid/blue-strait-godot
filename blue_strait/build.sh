#!/usr/bin/env bash
# Blue Strait motor forkunu derler (macOS ana makinesinde).
#   blue_strait/build.sh [tools|profile|templates|windows|linux|desktop|all] [--arch arm64|universal]
#                        [--linux-arch x86_64|arm64|all] [--release-only] [--no-install] [--single]
# tools     : editör ikilisi; oyunda yalnız headless araç (import, export, testler) olarak kullanılır.
# profile   : tools'un Instruments işaretli eşi (profiler=instruments: kare ve motor bölgeleri os_signpost olarak).
#             ~/.local/godot/blue-strait-profile/godot; oyun kendiliğinden seçmez: GODOT=... ile çalıştır,
#             Instruments'ta Points of Interest + Metal System Trace ile kaydet (ROADMAP 0.3). all'a girmez.
# templates : macOS şablonları (template_release + template_debug), macos.zip olarak paketlenir.
# windows   : Windows x86_64 şablonları, Mac'te MinGW-GCC ile çapraz derleme (brew install mingw-w64).
# linux     : Linux şablonları, Docker'da Godot'nun resmi buildroot SDK'sıyla (glibc 2.28; Steam Deck dahil).
#             desktop/all'a girmez, yalnız açıkça istenir; oda sunucusu için: linux --linux-arch arm64 --release-only.
# desktop   : templates + windows (macOS + Windows, şimdiki Steam hedefleri).
# all       : tools + desktop.
# Hassasiyet: varsayılan precision=double (ROADMAP A1; oyun 5 Aralık 2026'dan beri double motorla). Araç
#   ~/.local/godot/blue-strait-double/godot, şablonlar export_templates/<sürüm>.double/ (Godot'nun double editörü
#   orada arar, core/version.h). İkililer ve nesne dosyaları .double sonekli.
# --single  : eski tek hassasiyet (karşılaştırma ya da upstream hatası ayıklamak için): araç
#   ~/.local/godot/blue-strait/godot, şablonlar export_templates/<sürüm>/. Oyun bunu kullanmaz.
set -euo pipefail
cd "$(dirname "$0")/.."
ROOT="$PWD"

what="${1:-all}"; shift || true
arch="universal"; linux_arch="all"; linux_targets="template_release template_debug"; install=1; double=1
while [[ $# -gt 0 ]]; do
    case "$1" in
        --arch) arch="$2"; shift 2 ;;
        --linux-arch) linux_arch="$2"; shift 2 ;;
        --release-only) linux_targets="template_release"; shift ;; # linux: yalnız template_release (oda sunucusu)
        --no-install) install=0; shift ;;
        --single) double=0; shift ;;
        --double) double=1; shift ;; # eski adı, varsayılan zaten
        *) echo "bilinmeyen seçenek: $1" >&2; exit 2 ;;
    esac
done
case "$what" in tools|profile|templates|windows|linux|desktop|all) ;; *) echo "kullanım: $0 [tools|profile|templates|windows|linux|desktop|all] [--arch arm64|universal] [--linux-arch x86_64|arm64|all] [--no-install] [--single]" >&2; exit 2 ;; esac
P=(); SFX=""
if [[ $double == 1 ]]; then P=(precision=double); SFX=".double"; fi
case "$linux_arch" in x86_64|arm64) ;; all) linux_arch="x86_64 arm64" ;; *) echo "--linux-arch: x86_64|arm64|all" >&2; exit 2 ;; esac
wants() { # hedef adı: bu çağrı onu kapsıyor mu?
    case "$1" in
        tools) [[ "$what" == tools || "$what" == all ]] ;;
        linux) [[ "$what" == linux ]] ;;
        profile) [[ "$what" == profile ]] ;;
        *) [[ "$what" == "$1" || "$what" == desktop || "$what" == all ]] ;;
    esac
}

DEPS="$ROOT/bin/build_deps"
MVK="$DEPS/moltenvk/MoltenVK/MoltenVK/static/MoltenVK.xcframework"
JOBS="$(sysctl -n hw.ncpu)"
export BUILD_NAME="blue_strait"

deps() {
    [[ -d "$DEPS/accesskit" ]] || python3 misc/scripts/install_accesskit.py
    [[ -d "$DEPS/angle-x86_64-macos" ]] || python3 misc/scripts/install_angle.py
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
    scons platform=macos arch="$a" target="$target" vulkan_sdk_path="$MVK" -j"$JOBS" ${P[@]+"${P[@]}"} "$@"
}

archs() { if [[ "$arch" == universal ]]; then echo arm64 x86_64; else echo "$arch"; fi; }

lipo_or_copy() { # target
    local t="$1"
    if [[ "$arch" == universal ]]; then
        lipo -create "bin/godot.macos.$t$SFX.x86_64" "bin/godot.macos.$t$SFX.arm64" -output "bin/godot.macos.$t$SFX.universal"
    fi
}

template_version() {
    echo "$(python3 -c 'import version as v; n=f"{v.major}.{v.minor}"+(f".{v.patch}" if v.patch else ""); print(f"{n}.{v.status}{v.module_config}")')$SFX"
}

template_dir() { echo "$HOME/Library/Application Support/Godot/export_templates/$(template_version)"; }

install_template() { # kaynak hedef-adı
    local dest; dest="$(template_dir)"
    mkdir -p "$dest"
    cp -f "$1" "$dest/$2"
    template_version > "$dest/version.txt"
    # Shader baker'ın önbellek anahtarı motorun commit'ini içerir (GODOT_VERSION_HASH): başka commit'ten bir araçla
    # dışa aktarılan paketin pişirilmiş shader'larının hiçbiri eşleşmez. Oyunun tools/export.sh'ı bunu karşılaştırır.
    git -C "$ROOT" rev-parse HEAD > "$dest/$2.commit"
    echo "kuruldu: $dest/$2"
}

# --- Windows: MinGW-GCC çapraz derleme -------------------------------------------------------------
# D3D12 sürücüsü Godot'nun kendi Mesa NIR kütüphanesini (MIT) ister; install_d3d12_sdk_windows.py ayrıca
# Microsoft'un Agility SDK ve PIX paketlerini indirir, onlar derleme için gerekmez (Agility yalnız isteğe
# bağlı D3D12Core.dll kopyası, PIX profil aracı), bu yüzden yalnız NIR'i alıyoruz.
deps_windows() {
    command -v x86_64-w64-mingw32-gcc >/dev/null || { echo "MinGW yok: brew install mingw-w64" >&2; exit 1; }
    local nir; nir="$(sed -n 's/^mesa_version = "\(.*\)"/\1/p' misc/scripts/install_d3d12_sdk_windows.py)"
    if [[ "$(cat "$DEPS/mesa-x86_64-gcc/.version" 2>/dev/null)" != "$nir" ]]; then
        local tmp; tmp="$(mktemp -d)"
        gh release download "$nir" --repo godotengine/godot-nir-static --pattern godot-nir-static-x86_64-gcc-release.zip --dir "$tmp"
        rm -rf "$DEPS/mesa-x86_64-gcc" && mkdir -p "$DEPS/mesa-x86_64-gcc"
        unzip -q "$tmp/godot-nir-static-x86_64-gcc-release.zip" -d "$DEPS/mesa-x86_64-gcc" && rm -rf "$tmp"
        echo "$nir" > "$DEPS/mesa-x86_64-gcc/.version"
    fi
}

build_windows() {
    deps_windows
    local t
    for t in template_release template_debug; do
        local extra=(debug_symbols=no)
        [[ "$t" == template_release ]] && extra+=(production=yes)
        echo "== scons platform=windows arch=x86_64 target=$t ${extra[*]} ${P[*]+"${P[*]}"}"
        scons platform=windows arch=x86_64 use_mingw=yes target="$t" "${extra[@]}" ${P[@]+"${P[@]}"} -j"$JOBS"
        x86_64-w64-mingw32-strip "bin/godot.windows.$t$SFX.x86_64.exe" "bin/godot.windows.$t$SFX.x86_64.console.exe"
    done
    if [[ $install == 1 ]]; then
        install_template "bin/godot.windows.template_release$SFX.x86_64.exe" windows_release_x86_64.exe
        install_template "bin/godot.windows.template_debug$SFX.x86_64.exe" windows_debug_x86_64.exe
        install_template "bin/godot.windows.template_release$SFX.x86_64.console.exe" windows_release_x86_64_console.exe
        install_template "bin/godot.windows.template_debug$SFX.x86_64.console.exe" windows_debug_x86_64_console.exe
    fi
}

# --- Linux: Docker + Godot buildroot SDK --------------------------------------------------------------
# Kaynak ağacı Mac'teki klasörden değil bir Docker biriminden derlenir: hem dosya erişimi hızlı, hem de
# aynı ağaçta eşzamanlı ikinci bir scons (.sconsign veritabanı, üretilen başlıklar) çakışmaz.
LINUX_IMAGE="blue-strait-linux-builder"
LINUX_VOLUME="blue-strait-godot-src"

build_linux() {
    command -v docker >/dev/null && docker info >/dev/null 2>&1 || { echo "Docker çalışmıyor (Docker Desktop'u aç)." >&2; exit 1; }
    docker build --platform linux/amd64 -q -t "$LINUX_IMAGE" blue_strait/linux >/dev/null
    docker volume create "$LINUX_VOLUME" >/dev/null
    local hash; hash="$(git rev-parse HEAD)"
    echo "== kaynak Docker birimine eşitleniyor ($hash)"
    { git ls-files -z; find bin/build_deps/accesskit -type f -print0; } \
        | COPYFILE_DISABLE=1 tar --null -T - -cf - \
        | docker run --rm -i --platform linux/amd64 -v "$LINUX_VOLUME:/src" --entrypoint sh "$LINUX_IMAGE" \
            -c "tar -xf - -C /src && mkdir -p /src/.git && echo $hash > /src/.git/HEAD"
    mkdir -p bin/linux
    # shellcheck disable=SC2086
    docker run --rm --platform linux/amd64 -v "$LINUX_VOLUME:/src" -v "$ROOT/bin/linux:/out" \
        -e BUILD_NAME="$BUILD_NAME" -e TARGETS="$linux_targets" -e PRECISION="${SFX#.}" "$LINUX_IMAGE" $linux_arch
    if [[ $install == 1 ]]; then
        local a t
        for a in $linux_arch; do
            for t in $linux_targets; do
                install_template "bin/linux/godot.linuxbsd.$t$SFX.$a" "linux_${t#template_}.$a"
            done
        done
    fi
}

deps

if wants tools; then
    build editor arm64
    bin_tool="bin/godot.macos.editor$SFX.arm64"; tool_dir="$HOME/.local/godot/blue-strait"
    [[ $double == 1 ]] && tool_dir="$HOME/.local/godot/blue-strait-double"
    if [[ $install == 1 ]]; then
        mkdir -p "$tool_dir"
        # yanına kopyala, sonra taşı: çalışan bir araç (arka planda dışa aktarma) eski dosyada kalır, yerinde
        # değiştirilen ikiliyi macOS öldürebilir
        cp -f "$bin_tool" "$tool_dir/godot.new" && mv -f "$tool_dir/godot.new" "$tool_dir/godot"
        echo "araç kuruldu: $tool_dir/godot ($("$tool_dir/godot" --version))"
    fi
fi

if wants profile; then
    # Ayrı sonek: nesne dosyaları ve ikili normal araçtan ayrı (extra_suffix ikisine de eklenir).
    build editor arm64 profiler=instruments extra_suffix=instruments debug_symbols=yes # semboller: Instruments adları göstersin
    if [[ $install == 1 ]]; then
        mkdir -p "$HOME/.local/godot/blue-strait-profile"
        cp -f "bin/godot.macos.editor$SFX.arm64.instruments" "$HOME/.local/godot/blue-strait-profile/godot.new"
        mv -f "$HOME/.local/godot/blue-strait-profile/godot.new" "$HOME/.local/godot/blue-strait-profile/godot"
        echo "profil aracı kuruldu: $HOME/.local/godot/blue-strait-profile/godot ($("$HOME/.local/godot/blue-strait-profile/godot" --version))"
    fi
fi

if wants templates; then
    for a in $(archs); do
        build template_release "$a" production=yes debug_symbols=no
        build template_debug "$a" debug_symbols=no
    done
    lipo_or_copy template_release
    lipo_or_copy template_debug

    pkg="bin/blue_strait_templates$SFX"
    rm -rf "$pkg" && mkdir -p "$pkg/macos_template.app/Contents/MacOS"
    cp -R misc/dist/macos_template.app/. "$pkg/macos_template.app/"
    cp "bin/godot.macos.template_release$SFX.$arch" "$pkg/macos_template.app/Contents/MacOS/godot_macos_release.$arch"
    cp "bin/godot.macos.template_debug$SFX.$arch" "$pkg/macos_template.app/Contents/MacOS/godot_macos_debug.$arch"
    chmod +x "$pkg/macos_template.app/Contents/MacOS/"*
    (cd "$pkg" && rm -f macos.zip && zip -q -r -X macos.zip macos_template.app)

    [[ $install == 1 ]] && install_template "$pkg/macos.zip" macos.zip
fi

if wants windows; then build_windows; fi
if wants linux; then build_linux; fi
