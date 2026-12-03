#!/usr/bin/env bash
# Kapsayıcı içinde çalışır (blue_strait/build.sh linux çağırır). /src: kaynak (Docker birimi), /out: çıktı.
#   build_in_container.sh <arch...>   arch: x86_64 | arm64; TARGETS (ortam) derlenecek şablonlar, varsayılan ikisi
set -euo pipefail
cd /src
JOBS="${JOBS:-$(nproc)}"
BASE_PATH="$PATH"
for arch in "$@"; do
    case "$arch" in
        x86_64) sdk=/opt/sdk/x86_64-godot-linux-gnu_sdk-buildroot; triple=x86_64-godot-linux-gnu ;;
        arm64) sdk=/opt/sdk/aarch64-godot-linux-gnu_sdk-buildroot; triple=aarch64-godot-linux-gnu ;;
        *) echo "bilinmeyen arch: $arch" >&2; exit 2 ;;
    esac
    export PATH="$sdk/bin:$BASE_PATH"
    for target in ${TARGETS:-template_release template_debug}; do
        extra=(debug_symbols=no)
        [[ "$target" == template_release ]] && extra+=(production=yes)
        echo "== scons platform=linuxbsd arch=$arch target=$target ${extra[*]}"
        scons platform=linuxbsd arch="$arch" target="$target" "${extra[@]}" -j"$JOBS"
        bin="bin/godot.linuxbsd.$target.$arch"
        "$triple-strip" "$bin"
        cp -f "$bin" /out/
        file "/out/$(basename "$bin")"
    done
done
