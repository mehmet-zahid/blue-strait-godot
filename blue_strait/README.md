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

Ne yapacağımız ve hangi sırayla: [ROADMAP.md](ROADMAP.md).

## Kurallar

- **Godot'nun deposuna hiçbir şey gönderilmez** (issue, PR, yorum). Godot'nun 2026 katkı politikası yapay zekâ
  ajanlarını yasaklıyor. `upstream` remote'unun push adresi bilerek `DISABLED`.
- Kendi değişikliklerimizi upstream koduna olabildiğince küçük dokunuşlarla yaparız; mümkünse yeni dosya, yeni
  modül (`modules/`) ya da `#ifdef`'siz eklenti noktası. Upstream merge'lerinde çakışma yüzeyi küçük kalsın.
- Her değişiklik commit mesajında neden yapıldığını ve ölçümü söyler (önce/sonra). Oyun deposunda
  `bun run game:test` ve `bun run game:leaks` geçmeden motor değişikliği oyuna girmez.
- Fork'a özgü dosyalar `blue_strait/` altında.

## Derleme (macOS, Apple Silicon ana makinesi)

Gerekenler: Xcode, `scons` (`brew install scons`), `gh`; Windows için `brew install mingw-w64`; Linux için Docker
Desktop (Rosetta açık). AccessKit, ANGLE, MoltenVK ve Mesa NIR'i betik `bin/build_deps/` altına kendisi indirir
(Godot'nun kendi bağımlılık sürümleri + KhronosGroup MoltenVK).

**Hassasiyet:** motor 5 Aralık 2026'dan beri `precision=double` derlenir (ROADMAP A1): 40 km'lik haritalarda float32'nin
4 mm'lik adımı kokpiti ve gölgeleri titretiyordu. Her hedef varsayılan olarak double; `--single` eski hassasiyet.
GodotSteam'in double kütüphaneleri `blue_strait/build_godotsteam.sh --sdk <steamworks_sdk_165.zip>` ile derlenir.

```bash
blue_strait/build.sh tools                    # araç ikilisi → ~/.local/godot/blue-strait-double/godot (~5 dk)
blue_strait/build.sh templates                # macOS (universal) → export_templates/<sürüm>.double/macos.zip (~18 dk)
blue_strait/build.sh templates --arch arm64   # hızlı deneme: yalnız arm64
blue_strait/build.sh windows                  # Windows x86_64, MinGW-GCC çapraz derleme (~12 dk)
blue_strait/build.sh linux                    # Linux x86_64 + arm64, Docker + buildroot SDK (yarım, aşağıya bak)
blue_strait/build.sh desktop                  # templates + windows (Linux bilerek dahil değil)
blue_strait/build.sh all                      # tools + desktop
blue_strait/build.sh tools --single           # eski tek hassasiyet → ~/.local/godot/blue-strait/godot (oyun kullanmaz)
```

Profil: `blue_strait/build.sh profile` Instruments işaretli aracı kurar (`~/.local/godot/blue-strait-profile/godot`).
Oyun deposunda kayıt: `xcrun xctrace record --template "Metal System Trace" --time-limit 20s --output arena.trace
--launch -- ~/.local/godot/blue-strait-profile/godot --path game res://src/modes/arena/arena.tscn -- --bot`, sonra
`open arena.trace` (Points of Interest: Godot'nun kare ve motor bölgeleri; Metal: GPU zaman çizelgesi).

Görüntü ölçümü (`--write-movie` kaydı üstünde, `uv run --with numpy python ...`): `measure/jitter.py` ekran bölgesinin
kareden kareye kaymasını faz korelasyonuyla, `measure/flicker.py` kareler arası piksel değişimini verir.

- **Araç (`target=editor`)**: editör arayüzünü kullanmıyoruz; bu ikili oyun deposunda yalnız komut satırı aracı:
  içe aktarma (`--import`), dışa aktarma (`--export-release`) ve testler. Oyunun `tools/godot.sh`'ı önce bunu bulur.
- **Şablonlar (`template_release` `production=yes`, `template_debug`)**: oyuncuya giden motor. `BUILD_NAME=blue_strait`
  olduğu için sürüm dizesi `4.8.rc.blue_strait.<hash>` görünür. Kurulan dosyalar Godot'nun beklediği adlarla:
  `macos.zip`, `windows_{release,debug}_x86_64.exe` (+ `_console.exe` sarmalayıcıları),
  `linux_{release,debug}.{x86_64,arm64}`.

### Windows (Mac'te çapraz derleme)

- brew'un `mingw-w64` paketi (GCC, UCRT çalışma zamanı). `production=yes` MinGW'de tam LTO açar; 12 çekirdekte
  release ~5,5 dk, debug ~7 dk. Çıktı statik bağlı: yalnız Windows sistem DLL'leri + UCRT (Windows 10/11'de yerleşik).
- D3D12, Vulkan ve OpenGL (ANGLE) sürücülerinin üçü de içinde. D3D12 için yalnız Godot'nun `godot-nir-static`
  kütüphanesi (MIT) indirilir. `install_d3d12_sdk_windows.py`'nin ayrıca indirdiği Microsoft Agility SDK ve PIX
  derleme için gerekmez (Agility yalnız isteğe bağlı `D3D12Core.dll` kopyası; Windows'un kendi D3D12'si kullanılır),
  bu yüzden alınmaz.

### Linux (Docker + Godot buildroot SDK)

Öncelik macOS ve Windows; masaüstü Linux şablonları derlenmiyor (2 Aralık 2026, sahibin kararı). Derlenen tek Linux
şablonu oda sunucusunun `linux_release.arm64`'ü (oyun deposunda `tools/server/build.sh arm64 --image`):

```bash
blue_strait/build.sh linux --linux-arch arm64 --release-only
```

3 Aralık 2026'da bununla derlendi ve oda sunucusu (Oracle, arm64) bu motorla çalışıyor. Derleme Mac uyurken uzar
(bir koşu 8,5 saat sürdü); Mac'i uyanık tut. Yer açmak için:
`docker volume rm blue-strait-godot-src; docker image rm blue-strait-linux-builder`.


- `blue_strait/linux/Dockerfile`: Debian + Godot'nun resmi buildroot SDK'ları (`godotengine/buildroot`, GCC 15,
  glibc 2.28 sysroot; resmi Godot sürümleri de bununla derlenir). Şablonlar eski dağıtımlarda, Steam Runtime'da ve
  Steam Deck'te (SteamOS) çalışır. SDK'lar x86_64 ana makine ikilisi; Apple Silicon'da Rosetta ile koşar.
- Kaynak, Mac'teki klasörden değil `blue-strait-godot-src` Docker biriminden derlenir (`git ls-files` + AccessKit
  tar ile kopyalanır, `.git/HEAD` sürüm hash'i için yazılır). Böylece dosya erişimi hızlı ve Mac tarafında aynı
  anda koşan bir scons (macOS/Windows) ile `.sconsign` veritabanı çakışmaz. Çıktılar `bin/linux/` altına iner.
- Docker Desktop varsayılanı 4 çekirdek: ölçülen hızla şablon başına ~20-25 dk + LTO bağlama (dört şablon
  ~1,5-2 saat). Docker Desktop → Settings → Resources'ta çekirdek artırılırsa hızlanır.
- arm64 şablonları "Linux Server arm64" (sunucu) preset'i için; GodotSteam'in Linux arm64 kütüphanesi yok.

### Neden CI değil

Forkun GitHub Actions'ı da aynı işi yapabilirdi, ama yerel yol ağsız ve beklemesiz çalışıyor, sürümü bizim
makinemizdeki `blue-strait` dalı belirliyor ve upstream workflow'larına dokunmuyor. Makine değişirse ya da imzalı
Windows derlemesi gerekirse CI yeniden düşünülür.

## Upstream'i içeri almak

```bash
blue_strait/sync_upstream.sh
```

`master`'ı upstream'e ileri sarar, forka iter, sonra `blue-strait`'e merge eder. Çakışmada durur.
Ardından derle ve oyunun testlerini koş.
