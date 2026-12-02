# Blue Strait Linux şablon derleyicisi: Godot'nun resmi buildroot SDK'ları (GCC + glibc 2.28 sysroot),
# böylece şablonlar eski dağıtımlarda ve Steam Deck'te (SteamOS) çalışır. SDK'lar x86_64 ana makine ikilisi;
# Apple Silicon'da Docker Desktop bunu Rosetta ile koşturur.
FROM debian:bookworm-slim

RUN apt-get update \
 && apt-get install -y --no-install-recommends ca-certificates curl bzip2 python3 scons libwayland-bin file \
 && rm -rf /var/lib/apt/lists/*

ARG BUILDROOT_TAG=godot-2026.05.x-1
RUN mkdir -p /opt/sdk && cd /opt/sdk \
 && for t in x86_64-godot-linux-gnu aarch64-godot-linux-gnu; do \
      curl -fsSL "https://github.com/godotengine/buildroot/releases/download/${BUILDROOT_TAG}/${t}_sdk-buildroot.tar.bz2" | tar -xj \
      && "/opt/sdk/${t}_sdk-buildroot/relocate-sdk.sh"; \
    done

COPY build_in_container.sh /usr/local/bin/build_in_container.sh
WORKDIR /src
ENTRYPOINT ["/usr/local/bin/build_in_container.sh"]
