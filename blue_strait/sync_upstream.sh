#!/usr/bin/env bash
# Upstream Godot'yu forka çeker.
#   master      : godotengine/godot master'ının birebir aynası (üstüne hiçbir şey yazılmaz).
#   blue-strait : bizim motorumuz; upstream buraya merge edilir.
#   blue_strait/sync_upstream.sh [upstream-ref]   (varsayılan: upstream/master; ör. 4.8 dalı açılınca upstream/4.8)
# Çakışmada durur; çözüp `git commit` ile bitirirsin. Godot'nun deposuna hiçbir şey gönderilmez.
set -euo pipefail
cd "$(dirname "$0")/.."
ref="${1:-upstream/master}"

[[ -z "$(git status --porcelain)" ]] || { echo "çalışma ağacı temiz değil; önce commit/stash et" >&2; exit 1; }
git remote get-url upstream >/dev/null 2>&1 || git remote add upstream https://github.com/godotengine/godot.git
git remote set-url --push upstream DISABLED
git fetch upstream --tags --prune

git switch master
git merge --ff-only upstream/master
git push origin master

git switch blue-strait
before="$(git rev-parse HEAD)"
if git merge --no-edit "$ref"; then
    echo "birleşti: $(git log --oneline "$before..HEAD" | wc -l | tr -d ' ') yeni commit. Şimdi derle ve oyunun testlerini koş:"
    echo "  blue_strait/build.sh all && (cd ~/Desktop/blue-strait && bun run game:test && bun run game:leaks)"
else
    echo "ÇAKIŞMA: çöz, 'git add' ve 'git commit' ile bitir; sonra derle ve test et." >&2
    exit 1
fi
