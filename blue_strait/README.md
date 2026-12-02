# Blue Strait motoru (Godot forku)

Bu depo `godotengine/godot`'nun Blue Strait için forkudur. Oyunun kendisi ayrı depoda (`blue-strait`);
burada yalnız motor yaşar. Oyuna özel düşük seviye optimizasyonlar burada yapılır, upstream gelişmeleri
düzenli olarak içeri alınır.

## Dallar

| Dal | Ne |
|---|---|
| `master` | upstream `godotengine/godot` master'ının birebir aynası. Üstüne commit atılmaz. |
| `blue-strait` | Bizim motorumuz (varsayılan dal). Upstream buraya merge edilir, kendi değişikliklerimiz burada. |

Başlangıç noktası: upstream master, 2 Aralık 2026 (`8bcb7986fa`), sürüm **4.8-rc** (4.8-rc1 + sonrası düzeltmeler).
4.8 stable çıkınca `sync_upstream.sh` ile alınır; upstream `4.8` dalını açarsa `sync_upstream.sh upstream/4.8`.

## Kurallar

- **Godot'nun deposuna hiçbir şey gönderilmez** (issue, PR, yorum). Godot'nun 2026 katkı politikası yapay zekâ
  ajanlarını yasaklıyor. `upstream` remote'unun push adresi bilerek `DISABLED`.
- Kendi değişikliklerimizi upstream koduna olabildiğince küçük dokunuşlarla yaparız; mümkünse yeni dosya, yeni
  modül (`modules/`) ya da `#ifdef`'siz eklenti noktası. Upstream merge'lerinde çakışma yüzeyi küçük kalsın.
- Her değişiklik commit mesajında neden yapıldığını ve ölçümü söyler (önce/sonra). Oyun deposunda
  `bun run game:test` ve `bun run game:leaks` geçmeden motor değişikliği oyuna girmez.
- Fork'a özgü dosyalar `blue_strait/` altında.

## Derleme (macOS, Apple Silicon)

Gerekenler: Xcode, `scons` (`brew install scons`), `gh`. AccessKit, ANGLE ve MoltenVK'yı betik
`bin/build_deps/` altına kendisi indirir (Godot'nun kendi bağımlılık sürümleri + KhronosGroup MoltenVK).

```bash
blue_strait/build.sh tools                    # araç ikilisi → ~/.local/godot/blue-strait/godot
blue_strait/build.sh templates                # oyun motoru (universal) → export_templates/<sürüm>/macos.zip
blue_strait/build.sh templates --arch arm64   # hızlı deneme: yalnız arm64
blue_strait/build.sh all
```

- **Araç (`target=editor`)**: editör arayüzünü kullanmıyoruz; bu ikili oyun deposunda yalnız komut satırı aracı:
  içe aktarma (`--import`), dışa aktarma (`--export-release`) ve testler. Oyunun `tools/godot.sh`'ı önce bunu bulur.
- **Şablonlar (`template_release` `production=yes`, `template_debug`)**: oyuncuya giden motor. `BUILD_NAME=blue_strait`
  olduğu için sürüm dizesi `4.8.rc.blue_strait.<hash>` görünür.
- Windows ve Linux şablonları henüz bu makinede derlenmiyor (çapraz derleme araç zinciri gerekiyor).

## Upstream'i içeri almak

```bash
blue_strait/sync_upstream.sh
```

`master`'ı upstream'e ileri sarar, forka iter, sonra `blue-strait`'e merge eder. Çakışmada durur.
Ardından derle ve oyunun testlerini koş.
