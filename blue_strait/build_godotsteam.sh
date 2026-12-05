#!/usr/bin/env bash
# GodotSteam GDExtension'ı precision=double ile derler (ROADMAP A1: double motor tek hassasiyetli GodotSteam'i
# yükleyince yığın taşmasıyla çöküyor). Oyunun kullandığı sürüm: GodotSteam 4.24, Steamworks SDK 1.65
# (oyun deposu game/addons/godotsteam/VERSION.md).
#   blue_strait/build_godotsteam.sh [--sdk <steamworks_sdk_165.zip|klasör>] [--only macos|windows] [--warm]
# --sdk   : Valve'ın Steamworks SDK'sı (partner.steamgames.com/downloads, giriş ister; depoya girmez).
#           Bir kez verilir, bin/build_deps/godotsteam/sdk/ altına açılır.
# --warm  : SDK olmadan yalnız godot-cpp'yi derler (önbelleği ısıtır; GodotSteam'in kendi dosyaları hata verir).
# Çıktı: bin/godotsteam_double/{osx,win64}/libgodotsteam.<platform>.<hedef>.double.<arch>.<ek>
# Oyuna kurmak: dosyaları game/addons/godotsteam/{osx,win64}/ altına kopyala ve godotsteam.gdextension'a
# "macos.double.debug = ..." gibi double etiketli satırlar ekle; tek hassasiyetli motor bu satırları seçmez.
set -euo pipefail
cd "$(dirname "$0")/.."
ROOT="$PWD"

GS_TAG="v4.24-gde"
GS_REPO="https://codeberg.org/godotsteam/godotsteam.git"
GS="$ROOT/bin/build_deps/godotsteam"
OUT="$ROOT/bin/godotsteam_double"
JOBS="$(sysctl -n hw.ncpu)"

sdk=""; only="macos windows"; warm=0
while [[ $# -gt 0 ]]; do
    case "$1" in
        --sdk) sdk="$2"; shift 2 ;;
        --only) only="$2"; shift 2 ;;
        --warm) warm=1; shift ;;
        *) echo "bilinmeyen seçenek: $1" >&2; exit 2 ;;
    esac
done

if [[ ! -d "$GS/.git" ]]; then
    git clone -q --depth 1 --branch "$GS_TAG" "$GS_REPO" "$GS"
fi
git -C "$GS" submodule update --init --depth 1 godot-cpp

# Mac'ten MinGW'ye çapraz derlemede SCons'un Apple aracı SHLINKFLAGS'e -dynamiclib koyuyor; MinGW -shared ister,
# yoksa DLL yerine exe bağlar ("undefined reference to WinMain"). Kopyadaki SConstruct'a bir kez eklenir.
if ! grep -q "blue_strait: mingw shared" "$GS/SConstruct"; then
    python3 - "$GS/SConstruct" <<'EOF'
import sys
p = sys.argv[1]
s = open(p).read()
fix = ('# blue_strait: mingw shared\n'
       'if env["platform"] == "windows" and env.get("use_mingw"):\n'
       '    env["SHLINKFLAGS"] = ["$LINKFLAGS", "-shared"]\n\n')
s = s.replace("library = env.SharedLibrary(", fix + "library = env.SharedLibrary(", 1)
open(p, "w").write(s)
EOF
fi

if [[ -n "$sdk" ]]; then
    rm -rf "$GS/sdk.new" && mkdir -p "$GS/sdk.new"
    if [[ -d "$sdk" ]]; then cp -R "$sdk/." "$GS/sdk.new/"; else unzip -q "$sdk" -d "$GS/sdk.new"; fi
    # zip'in içinde sdk/ klasörü olur; public/ ve redistributable_bin/ onun altında
    src="$GS/sdk.new"; [[ -d "$src/sdk/public" ]] && src="$src/sdk"
    [[ -f "$src/public/steam/steam_api.h" ]] || { echo "SDK'da public/steam/steam_api.h yok: $sdk" >&2; exit 1; }
    rm -rf "$GS/sdk" && mv "$src" "$GS/sdk" && rm -rf "$GS/sdk.new"
fi
if [[ $warm == 0 && ! -f "$GS/sdk/public/steam/steam_api.h" ]]; then
    echo "Steamworks SDK yok: --sdk <steamworks_sdk_165.zip> ver (ya da --warm ile yalnız godot-cpp)." >&2
    exit 1
fi
if [[ -f "$GS/sdk/public/steam/steam_api.h" ]]; then
    v="$(grep -m1 -oE '^v1\.[0-9]+' "$GS/sdk/Readme.txt" 2>/dev/null || true)"
    echo "== Steamworks SDK ${v:-?} (beklenen 1.65)"
fi

keep=(); [[ $warm == 1 ]] && keep=(-k)
for p in $only; do
    for t in template_debug template_release; do
        case "$p" in
            macos)
                echo "== GodotSteam macos universal $t double"
                (cd "$GS" && scons ${keep[@]+"${keep[@]}"} platform=macos arch=universal target="$t" precision=double -j"$JOBS") || [[ $warm == 1 ]]
                ;;
            windows)
                command -v x86_64-w64-mingw32-gcc >/dev/null || { echo "MinGW yok: brew install mingw-w64" >&2; exit 1; }
                echo "== GodotSteam windows x86_64 $t double"
                (cd "$GS" && scons ${keep[@]+"${keep[@]}"} platform=windows arch=x86_64 use_mingw=yes target="$t" precision=double -j"$JOBS") || [[ $warm == 1 ]]
                ;;
            *) echo "--only: macos|windows" >&2; exit 2 ;;
        esac
    done
done
[[ $warm == 1 ]] && { echo "godot-cpp ısındı."; exit 0; }

mkdir -p "$OUT/osx" "$OUT/win64"
find "$GS/bin" -name 'libgodotsteam.macos.*.double.*.dylib' -exec cp -f {} "$OUT/osx/" \;
find "$GS/bin" -name 'libgodotsteam.windows.*.double.*.dll' -exec cp -f {} "$OUT/win64/" \;
ls -la "$OUT"/osx "$OUT"/win64
