# Blue Strait motoru — yol haritası

4 Aralık 2026. Taban: `blue-strait` dalı, upstream 4.8-rc (`8bcb7986fa`).

Bu belge forkta neyi, hangi sırayla ve neden yapacağımızı söyler. Her madde oyunun kendi ölçümlerine ya da motor
kodunda gösterilebilen bir eksiğe dayanır. Ölçüm kaynakları oyun deposunda: `docs/ARCHITECTURE.md` → Performans
bütçesi, `.claude/skills/blue-strait-troubleshooting/SKILL.md`, `game/data/desktop.json`.

## Durum özeti

| # | İş | Nerede | Merge riski | Durum |
|---|---|---|---|---|
| 0.1 | Shader Baker | oyun (`export_presets.cfg`, `tools/export.sh`) | yok | **bitti (5 Ara)**: açık; Mac soğuk ilk açılış 112–138 sn → 18–35 sn; Windows PC'de ölçülecek |
| 0.2 | Metal GPU zamanını yeniden ölç | oyun (`dyn_res`) | yok | **bitti (5 Ara)**: kod değişikliği gerekmedi |
| 0.3 | Profiler şablonu | `build.sh` | yok | **bitti (5 Ara)**: `build.sh profile` |
| 0.4 | PGO + CPU hedefi | `build.sh` | yok | bekliyor |
| 0.5 | Güneşte contact shadows | oyun | yok | bekliyor |
| 0.6 | 3B dokularda VRAM sıkıştırması | oyun (`.import`) | yok | **bitti (5 Ara)**: 56 doku BC7/ASTC, arena VRAM 1887 → 1759 MB |
| 0.7 | Metal pipeline önbelleği (MTLBinaryArchive) | motor | orta | 1. adım **bitti (5 Ara)**, arşiv kaydı düzeltildi (`c94e24be15`); 2. adım sonra |
| A1 | `precision=double` | `build.sh` + oyun | yok | **bitti (5 Ara)**: oyun ve oda sunucusu double motorda |
| A2 | Kameraya göreli render | motor | orta | ertelendi: A1 kokpit ve gölgeyi çözdü |
| B | Gölge basamaklarını kademeli güncelleme | motor | düşük | **bitti (5 Ara)**: `7cbceeda66`, oyunda aralık 3 |
| C | Ölçekleyiciler: FSR 3.1, DLSS, MetalFX ara kare | motor | orta | C1 FSR 3.1 **bitti (5 Ara)** (`20610ce93a`); C2 DLSS planlandı (RTX'li Windows PC gerekir) |
| D1 | Fiziksel atmosfer (LUT) | oyun (`CompositorEffect`) | yok | bekliyor |
| D2 | Bulutlarda zamansal yeniden kullanım | oyun (`CompositorEffect`) | yok | bekliyor |
| D3 | `flight_core` GDExtension | oyun + `native/` | yok | sahibin kararı |
| E1 | Oda sunucusu için `build_profile` | `build.sh` | yok | sonra |
| E2 | Mobil: doku akışı, Metal VRS | oyun | yok | sonra |

Önerilen sıra: 0.x → A1 → B → (A1 yetmezse A2) → C. D maddeleri forktan bağımsız, oyun tarafında ayrıca yürür.

## Öncelik (5 Aralık 2026, sahip)

Oyuncuların çoğu **Windows**'tan oynayacak; Mac'te çalışması yeterli. Mac'in soğuk ilk açılışı (0.1, 0.7) bu yüzden
duraklatıldı; yapılanlar (aşağıda) kalıyor. Sıradaki işler Windows'a doğrudan yarayanlar: gerçek bir Windows PC'de
ölçüm (ilk açılış dahil; D3D12'nin kendi pipeline önbelleği var), B (gölge basamakları), 0.6 (VRAM sıkıştırması),
C (FSR 3.1 / DLSS).

Mac ilk açılışında ne yapıldı, ne kaldı:
- Yapıldı: araç/şablon commit uyuşmazlığı bulundu ve koruma eklendi (pişirilmiş 112 dosyanın hiçbiri eşleşmiyordu);
  baker'ın geçersiz Metal kapsayıcısı oyunu çökertiyordu, düzeltildi (`451e9147ce`); Metal pipeline arşivi açıldı
  (`fc463f84c4`; ikinci açılıştan itibaren pipeline'lar arşivden); oyun tarafında shader toplama aracı ve 119 malzeme,
  `tools/export.sh` baker için pencereli dışa aktarıyor.
- Sonra (5 Aralık 2026, akşam) bitirildi: toplanan malzemeler + baker + en düşük macOS 14 ile soğuk ilk açılış
  (bütün önbellekler silinmiş) **112–138 sn → 18–35 sn** (`blue_strait/measure/first_launch.py --cold`). Baker'ın
  önbellek anahtarı platform/sürücü/en düşük OS'u içermiyordu: Windows dışa aktarımı Mac'in sonuçlarını kullanıp
  yalnız 79 grup pişiriyordu (`73947ca197`); şimdi 312 grup SPIR-V (63 MB). Metal arşivi hiç kaydedilmiyordu
  (fragment'sız gölge boru hatları, `c94e24be15`); şimdi ikinci açılışta boru hatlarının tamamı arşivden.
- Kalan: Mac'te ilk açılışın son birkaç saniyesi için önceden derlenmiş Metal arşivi (0.7 2. adım). Windows'ta ilk
  açılış gerçek bir PC'de ölçülecek (pişirilmiş SPIR-V + Vulkan sürücüsünün kendi önbelleği).

## Durum: nerede duruyoruz

- M4 Pro, YÜKSEK, 1600×900: kare ~5 ms, **GPU'ya bağlı**. Render CPU ~0,6–0,7 ms, ~900 çizim çağrısı, ~0,9 M üçgen.
  Maliyet dolguda (fragment).
- Ana iş parçacığı: script ~1,9 ms, fizik tiki ~2 ms (sim adımı ~1,3 + botlar ~0,6). M4 Pro'da sorun değil, zayıf
  Windows dizüstülerde darboğaz olur.
- Sahibin MacBook'unda 15–30 fps görüldü: düşük uçta asıl kaldıraç ölçekleme ve GPU maliyeti.
- 40 km'de float32 hassasiyeti görünür hata veriyor: kokpit titremesi (shader hilesiyle çözüldü), gölge adımları
  (çözülmedi), motion vector düzeltmesi (ikinci hile).
- Denenip ölçümle geri alınanlar: occlusion culling (arazi occluder'ı +0,15–0,2 ms render CPU, kazanç yok).

## Yapmayacaklarımız (ve neden)

| İş | Neden değil |
|---|---|
| Nanite benzeri sanal geometri, meshlet | Darboğaz üçgen değil piksel. 0,9 M üçgen az. |
| Lumen, SDFGI, VoxelGI | Açık gökyüzü altında uçuyoruz. Arazi AO'su ve gök görünürlüğü zaten pişiriliyor. |
| Occlusion culling, GPU güdümlü çizim | Ölçüldü, kazanç yok. Render CPU zaten 0,6 ms. Kapalı bir şehir haritası gelirse yeniden ölç. |
| Async compute | `RenderingDeviceGraph` tek kuyrukla çalışıyor. Değişiklik derin ve upstream'in en çok değişen yerinde. Upstream'i bekle. |
| Metal 4 sürücüsü | Upstream yer ayırmış (`drivers/metal/rendering_device_driver_metal.h:57`, `MTL4` yalnız bildirilmiş). Upstream'i bekle. |

## Çalışma kuralları

- Her madde önce ve sonra ölçülür: oyunda `dev/render_bench.gd` (üç tekrarın en iyi p50'si, p95/p99), aynı sahne
  komutlarıyla (CEPHE bot, ÇÖL ve VADİ sabit kameraları). Sayılar commit mesajına yazılır.
- Görüntü değişiklikleri `--write-movie` kaydıyla gözle ve gerektiğinde faz korelasyonuyla (kokpit titremesi
  ölçümü) doğrulanır. İki renderer da kontrol edilir (Forward+ ve `gl_compatibility`).
- Motor değişikliği oyuna girmeden önce: `bun run game:test`, `bun run game:leaks`, macOS dışa aktarımı.
- Motor koduna küçük ve yerel dokunulur. Fork gerektirmeyen iş (`CompositorEffect`, proje ayarı, derleme bayrağı)
  forka girmez.

---

## 0. Merge maliyeti sıfır olanlar

### 0.1 Shader Baker
- **Neden:** `desktop.json` → `dynamic_resolution.warm_s` sahnenin ilk 3 saniyesini "gölgelendirici derleme"
  yüzünden saymıyor. Shader derleme takılması oyuncuya görünüyor. `export_presets.cfg`'de hiçbir preset'te
  `shader_baker/enabled` yok (varsayılan kapalı, `editor/export/editor_export_platform_pc.cpp:72`).
- **Yapılacak:** macOS ve Windows preset'lerinde `shader_baker/enabled=true`. D3D12 (DXIL) pişirmenin Mac'te çalışıp
  çalışmadığını doğrula. Çalışmıyorsa Windows'ta yalnız Vulkan pişir ya da o preset'i Windows'ta dışa aktar.
- **Ölçüm:** ilk 5 saniyenin kare süresi grafiği (p99, en uzun kare), önce ve sonra. Dışa aktarma süresi ve paket
  boyutundaki artış.
- **Bitti:** ilk açılışta ve yeni bir sahne yüklenirken 50 ms'yi aşan kare yok. `warm_s` düşürülebilir.

#### 0.1 ölçümü (5 Aralık 2026, M4 Pro, macOS release paketi)
Ölçüm: dışa aktarılmış paket, oyuncunun yolu (`--autolaunch=arena --bot`, menü → yükleme → arena), `--print-fps`
saniye satırları zaman damgasıyla (Python `pty` sarmalayıcısı: release derleme stdout'u satır satır boşaltmıyor).
"Soğuk" = oyuncunun gerçek ilk açılışı: Godot'nun `user://shader_cache` ve `user://vulkan`'ı ile macOS'un uygulamaya
ait Metal derleme önbelleği (`$(getconf DARWIN_USER_CACHE_DIR)com.bluestrait.game/com.apple.metal`) silinmiş.

| Paket | Menünün ilk karesi | Arenada oynanabilir | Not |
|---|---|---|---|
| Baker kapalı, soğuk | 38 sn | **119 sn** | menüden arenaya geçişte ~74 sn neredeyse donuk |
| Baker açık (yalnız SPIR-V), soğuk | 37 sn | **116 sn** | ~3 sn kazanç |
| Baker kapalı, önbellekli | ilk saniye | ~4 sn | geçişte tek saniyelik düşüş |

- **Asıl sorun ilk açılış:** oyuncu ilk açılışta ~2 dakika bekliyor, çoğu donuk pencere. Steam'de "çöktü" sanılıp
  iade sebebi olur. Maliyetin neredeyse hepsi Metal derlemesi (MSL → GPU kodu); GLSL → SPIR-V pişirmek ~3 sn kazandırıyor.
- **Baker `--headless`'ta sessizce çalışmaz:** `RendererSceneRenderRD` ister
  (`editor/export/shader_baker/shader_baker_export_plugin.cpp`). Oyunun `tools/export.sh`'ı `--headless` dışa aktarıyor.
  Pencereli dışa aktarma 94 → 414 sn sürdü, paket +16 MB.
- **Mac'te `.metallib` için Metal Toolchain gerekiyor:** Xcode 27'de ayrı bileşen
  (`xcodebuild -downloadComponent MetalToolchain`, 839 MB; 5 Aralık'ta kuruldu); yokken "Metal shader baking limited to
  SPIR-V" uyarısı verip yalnız SPIR-V pişiriyor.
- **`.metallib` pişirmek de çözmüyor (5 Aralık 2026):** aynı worktree'den pencereli dışa aktarılan iki paket, soğuk:
  baker kapalı 52 / 40 sn menü, 138 / 118 sn oynanabilir; `.metallib` pişirilmiş 56 / 40 sn menü, 135 / 124 sn
  oynanabilir. Fark koşular arası oynamanın içinde. Pişirilmiş paket +23 MB, dışa aktarma 96 → 130 sn.
- **Zaman nereye gidiyor (profil aracı, `xctrace --attach`, soğuk):** donma boyunca sürecin bütün iş parçacıkları
  boşta (ana iş parçacığı 0 ms örnek): Godot pipeline oluşturmayı eşzamanlı bekliyor, iş macOS'un ayrı süreci
  `MTLCompilerService`'te (GPU'ya özgü son derleme). Godot'nun Metal sürücüsünün kendi işaretleri: 334
  `render_pipeline_create` (ortalama 2,3 sn), 2.207 `shader_compile`. `.metallib` yalnız derleyicinin ön yüzünü atlatır;
  GPU koduna çevirme pipeline oluşturulurken yine yapılır. Asıl çare 0.7.
- **Yan bulgu:** pencereli editör dokuların "detect 3D" algılamasını tetikledi (bkz. 0.6). Baker için pencereli
  dışa aktarma gerekiyorsa önce 0.6'ya karar verilmeli, yoksa her dışa aktarma `.import` dosyalarını değiştirir.
- Ayar kapalı kalıyor: ölçülebilir kazanç yok. 0.7'den sonra yeniden ölçülür (arşiv `.metallib`'den beslenir).
- Bu bir motor değişikliği gerektirmeyebilir; gerekirse oyun tarafında ilk açılışta yükleme ekranı arkasında pipeline
  ısıtma da düşünülür (oyuncu donuk pencere yerine ilerleyen bir çubuk görür).

### 0.2 Metal'de GPU zamanı
- **Neden:** `dyn_res` Metal'de GPU süresi alamadığı için duvar saati sezgisiyle karar veriyor. O ölçüm 4.7.2'deydi.
  4.8'in Metal 3 sürücüsü zaman damgalarını `supportsCounterSampling(AtStageBoundary)` ile uyguluyor
  (`drivers/metal/rendering_device_driver_metal3.cpp:96`, `:318`).
- **Yapılacak:** forkun motoruyla `RenderingServer.viewport_get_measured_render_time_gpu` ve
  `RenderingDevice.get_captured_timestamp_gpu_time` değerlerini oku. Sıfırdan farklıysa `dyn_res.gd`'de Metal için
  de GPU yolunu aç.
- **Bitti:** Mac'te dinamik çözünürlük Vulkan ve D3D12'deki gibi GPU süresine oranla karar veriyor.
- **Sonuç (5 Aralık 2026):** Metal 4.8'de GPU süresini veriyor: boş bir sahnede 120 karenin hiçbirinde sıfır yok
  (medyan 6,4 ms; aynı sahne Vulkan/MoltenVK'da 5,5 ms). `dyn_res.gd` GPU süresi 0'dan büyükse zaten onu kullandığı
  için kod değişikliği gerekmedi. Arena ULTRA bot, `--dyn-res=60 --dyn-log`: GPU 20 → 10 ms'ye inince ölçek
  0,60 → 0,80, yük artınca geri iniyor. Oyunun notları (`dyn_res.gd`, `desktop.json`, ARCHITECTURE) güncellendi.

### 0.3 Profiler şablonu
- **Neden:** hangi geçişin (gölge, bulut, arazi, SMAA, ölçekleyici) ne kadar sürdüğünü görmeden B, C ve D
  maddelerinin hedefi seçilemez.
- **Yapılacak:** `build.sh profile` hedefi: `template_release` + `profiler=instruments` (Xcode Instruments'ın
  Points of Interest'ı) ve isteğe bağlı `profiler=tracy`. Normal şablonlardan ayrı bir klasöre kurulur.
- **Bitti:** CEPHE bot sahnesinin Instruments'ta geçiş geçiş GPU ve CPU dökümü alınabiliyor. Döküm bu belgeye eklenir.
- **Sonuç (5 Aralık 2026):** `blue_strait/build.sh profile`: araç ikilisi (template değil: oyun geliştirmede araçla
  koşuyor) `profiler=instruments extra_suffix=instruments` ile, ~3 dk, `~/.local/godot/blue-strait-profile/godot`.
  Normal derlemeden ayrı sonekli, oyun kendiliğinden seçmez. Doğrulama: arena bot 20 sn `xctrace` kaydında
  `org.godotengine.godot` alt sisteminden ~18.800 işaret (kare başına render aygıtı aşamaları, fizik adımı, shader
  derlemeleri). Kullanım README'de. CEPHE dökümü B maddesinden önce alınır.

### 0.4 PGO ve CPU hedefi
- **Neden:** script + fizik ≈ 4 ms. GDScript VM'in büyük dispatch döngüsü profil güdümlü derlemeden çok yararlanır
  (beklenti %5–15 CPU). Yalnız derleme bayrağı, motor koduna dokunmaz.
- **Yapılacak:**
  1. `-fprofile-generate` (clang, macOS arm64) ile şablon, sabit tohumlu bot maçı (`--fixed-fps 60`, CEPHE + arena)
     ile profil topla, `-fprofile-use` ile yeniden derle. Windows'ta MinGW-GCC için aynısı.
  2. arm64 diliminde `-mcpu=apple-m1` (bütün Apple Silicon Mac'lerde güvenli).
  3. Windows x86_64: `x86-64-v2` güvenli. `v3` (AVX2) ancak ölçülebilir kazanç varsa ve Steam donanım anketine
     bakılarak.
- **Ölçüm:** `dev/sim_bench.gd` ve `render_bench`'in `script` / `physics` sütunları. `SIM_HASH` parmak izi
  değişmemeli (determinizm).
- **Bitti:** CPU tarafında ölçülmüş kazanç ve parmak izi aynı. Profil toplama `build.sh`'a otomatik bağlı.

### 0.6 3B dokularda VRAM sıkıştırması (5 Aralık 2026'da bulundu)
- **Neden:** Godot dokuları `detect_3d/compress_to` ile 3B'de kullanıldıklarını görünce GPU sıkıştırmasına (S3TC/BPTC,
  ETC2/ASTC) çevirir; bu algılama yalnız renderer'ı olan editörde çalışır. Oyun hep `--headless` içe aktarıldığı için
  hiç çalışmamış: uçak (fleet), gemi, kokpit, kara araçları, misafir uçaklar, helikopterler ve Boğaz arazisindeki
  64 doku kayıpsız duruyor: GPU'da ~331 MB; sıkıştırmalı ~83 MB (mipmap dahil tahmin). Bant genişliği de düşer.
- **Yapılacak:** bu dokulara `compress/mode=2` (VRAM sıkıştırmalı) ver; normal haritalara `compress/normal_map`.
  Kahraman uçaklarda kalite gözle karşılaştırılır (hangar ve kovalama kamerası), gerekirse `compress/high_quality`
  (BPTC). `game:leaks` VRAM'i yazar, önce/sonra kıyaslanır. Mobil paket ETC2/ASTC ile ayrıca kontrol edilir.
- **Bitti:** VRAM ölçümle düşmüş, görüntü farkı kabul edilebilir (sahip karar verir).
- **Sonuç (5 Aralık 2026):** 56 doku (filo 38, kokpit 10, misafir 6, gemi 2) `compress/mode=2`,
  `compress/high_quality=true` (BC7 / ASTC). Arena VRAM 1887 → 1759 MB; hangar ve kovalama kamerasında görüntü aynı.
  Boğaz arazisi dokuları zaten sıkıştırmalıydı.

### 0.7 Metal pipeline önbelleği (MTLBinaryArchive) (5 Aralık 2026'da bulundu)
- **Neden:** oyuncunun Mac'teki ilk açılışı ~2 dakika (38 sn'de menü, ~119 sn'de oynanabilir arena; 0.1 ölçümü),
  çoğu donuk pencere. Zaman Apple'ın Metal derleyicisinde pipeline başına GPU koduna çevirmede geçiyor ve Godot bunu
  ana iş parçacığında bekliyor. Steam'de "çöktü" sanılıp iade sebebi olur.
- **Motorda durum:** Godot'nun Metal sürücüsünde `MTLBinaryArchive` tesisatı var ama kapalı:
  `RenderingDeviceDriverMetal::pipeline_cache_create` doğrudan `false` döndürüyor ("metal-cpp'ye geçince yeniden
  açılacak", `drivers/metal/rendering_device_driver_metal.cpp:1640`); pipeline oluştururken arşivi kullanan kod yerinde
  (`:2255`, `:2347`).
- **Yapılacak, iki adım:**
  1. Arşivi metal-cpp ile aç (`newBinaryArchive`, `addRenderPipelineFunctions`, `serializeToURL`): ikinci ve sonraki
     açılışlar ve yeni sahneler arşivden gelir. macOS'un kendi önbelleği bunun bir kısmını zaten yapıyor; kazanç ölçülür.
  2. İlk açılış için: oyunu bir kez gezip pipeline listesini topla (harvest), Apple'ın çevrimdışı araçlarıyla
     (`metal-tt` + pipeline betiği) desteklenen GPU aileleri (Apple Silicon nesilleri, gerekirse AMD/Intel Mac) için
     arşiv üret ve pakete koy. İlk açılışta GPU kodu hazır gelir.
- **Ara çare (oyun tarafı, motor beklemeden):** ilk açılışta yükleme ekranı arkasında pipeline ısıtma ve ilerleme
  çubuğu: oyuncu donuk pencere yerine ilerleyen bir ekran görür. Toplam süreyi kısaltmaz.
- **Windows:** D3D12'de benzer bir ilk açılış maliyeti olabilir; gerçek bir Windows PC'de ölçülmeli.
- **Bitti:** soğuk ilk açılışta menü ve arena birkaç saniyede; 0.1 yöntemiyle ölçülmüş.

### 0.5 Güneşte contact shadows
- **Neden:** 4.8 ışık başına ekran uzayı contact shadows getirdi (`servers/rendering/rendering_server.h:328`,
  `light_set_allow_contact_shadows`). Yakın planda jet panelleri, kokpit ve hangar ayrıntısı ucuza artar.
- **Yapılacak:** güneş ışığında aç, `desktop.json`'a ön ayar anahtarı olarak ekle (YÜKSEK ve ULTRA).
- **Bitti:** maliyet ölçülmüş, görüntü karşılaştırması yapılmış.

---

## A. Büyük dünya hassasiyeti

### A1. `precision=double` deneme derlemesi
- **Neden:** 40 km'de float32 4 mm adımla ilerliyor. Kokpit ±4 px titriyordu ve `cockpit_seat.gdshaderinc` hilesiyle
  çözüldü. Gölgeler hâlâ adım atıyor. Motion vector için `prev_seat_eye` hilesi gerekti. Haritalar büyüdükçe bu
  sınıf hata çoğalacak.
- **Motorda hazır olan:** `SConstruct:192` `precision=double`. CPU'daki bütün `Vector3`/`Transform3D` double olur.
  Forward+ vertex konumunu GPU'da emüle edilmiş double ile hesaplar (`two_sum` / `double_add_vec3`,
  `servers/rendering/renderer_rd/shaders/forward_clustered/scene_forward_clustered.glsl:188`).
- **Bilinen sınırlar:**
  - Shader dünya koordinatı, `MODEL_MATRIX` ya da `SKIP_TRANSFORM` kullanırsa emülasyon devre dışı kalır
    (`scene_forward_clustered.glsl:337`). Arazi, deniz, bulut ve world-space shader'larımızın çoğu bunlardan.
  - Gölge matrisleri emülasyondan geçmez.
  - GDExtension'lar aynı hassasiyetle derlenmeli: GodotSteam'i godot-cpp ile `precision=double` olarak kendimiz
    derleriz.
- **Yapılacak:** `build.sh`'a `--double` seçeneği. Oyunu double motorla aç, testleri koş, sonra:
  1. Kokpit hilesini geçici olarak kapatıp titremeyi faz korelasyonuyla ölç (önce 2,63 px rms).
  2. Gölge adımını 40 km'de kayıtla ölç.
  3. Kare süresi ve bellek farkı.
- **Karar:** kokpit hilesiz titremiyorsa ve maliyet ihmal edilebilirse double kalıcı olur. Gölge ve world-space
  shader'lar sorun çıkarırsa A2'ye geçilir.

#### A1 sonucu (5 Aralık 2026)

Derleme: `blue_strait/build.sh tools --double` → `~/.local/godot/blue-strait-double/godot`
(`4.8.rc.double.blue_strait.83549100c`, nesne dosyaları `.double` sonekiyle ayrı, tek hassasiyetli derlemeye dokunmaz).
Deney oyunun APFS klonunda yapıldı (`cp -c`, asıl oyun klasörüne dokunulmadı).

Sahne: İLK IŞIK, katapultta bekleyen kokpit (gemi 40 km'de), `--cockpit=3d --force-draw`, 1600×900,
`--write-movie` 30 fps, 900 kare, ilk 240 kare atlandı (659 kare çifti). Kare çiftleri arası kayma faz korelasyonuyla
(alt piksel), panel bölgesi 512×256.

| Motor | Kokpit hilesi | Panel kayması rms / tepe | Yan konsol değişimi ort. / p99 / >12 olan piksel |
|---|---|---|---|
| tek | açık (bugünkü oyun) | 0,036 / 0,08 px | 1,95 / 18,9 / %3,4 |
| tek | kapalı | **0,304 / 1,01 px** | 2,24 / 13,5 / %3,9 |
| double | kapalı | **0,036 / 0,08 px** | 1,69 / **9,1** / %2,5 |

- **Kokpit:** double motor hilesiz, hileli tabanla aynı sonucu veriyor (0,036 px, MJPEG gürültüsü düzeyi).
  `cockpit_seat.gdshaderinc` ve motion vector için `prev_seat_*` düzeneği silinebilir.
- **Gölge:** statik yan konsolda kareler arası değişimin p99'u yarıya iniyor (18,9 → 9,1). Bu, gölge adımının
  büyük ölçüde gittiğini gösteriyor. Ekranda başka hareketli şeyler (MFD, buhar) olduğu için kesin değil, gözle
  kontrol edilmeli.
- **Maliyet:** yok. Isınmış shader önbelleğiyle iki koşu: CPU render 0,52 / 0,53 ms, GPU 15,9 / 15,8 ms (tek / double).
  İlk koşuda double shader varyantları derlendiği için CPU render 1,8 ms görünür, ölçerken önbelleği ısıt.
- **Testler:** `bun run game:test` tek motorla 108 test 0 hata, double motorla 8 hata. Hepsi oyun tarafında:
  - 6 × `test_net_session`: `NetProtocol` konumu ve benzerlerini `put_float` ile 32 bit gönderiyor. Tek
    hassasiyette sim durumu zaten float32 olduğu için gidiş-dönüş birebir eşitti ve tahmin "mikrometresine" tutuyordu.
    Double'da ya hassas alanlar `put_double` ile gider ya da sim durumu her tikte float32'ye yuvarlanır.
  - `test_arena_detection_lock`: test hedefi 0,001 m/s ile yerleştiriyor, `FlightModel.reset` ise
    `velocity.length() > 1e-3` istiyor. float32'de 0,001 biraz büyük yuvarlandığı için geçiyordu, double'da eşit
    olduğu için hedefler hep ileri bakıyor. Test fikstürü düzeltmesi (ör. 0,01 m/s).
  - `test_mission_night_hawk`: sim yörüngesi değişti, görev 5,5 → 4,9 dk sürdü (eşik 5 dk). Sim sayıları
    değiştiği için beklenen. Eşik ya da senaryo gözden geçirilir.
- **Çökme:** GodotSteam (tek hassasiyetli godot-cpp ile derlenmiş) double motorda açılışta yığın taşmasıyla çöküyor
  (`__stack_chk_fail`, `libgodotsteam...dylib`). Deneyde eklenti kapatıldı. Oyun Steam'e yalnız
  `Engine.has_singleton("Steam")` ile eriştiği için eklentisiz sorunsuz açılıyor.

**Öneri: double'a geç, A2'yi ertele.** Geçiş için yapılacaklar:
1. ~~GodotSteam'i kaynağından `precision=double` ile derle (macOS universal, Windows x86_64).~~ Yapıldı (5 Aralık
   2026): `blue_strait/build_godotsteam.sh --sdk <steamworks_sdk_165.zip>` → `bin/godotsteam_double/`. GodotSteam
   4.24 (`v4.24-gde`, en güncel) + Steamworks SDK 1.65 (en güncel; SDK'nın `libsteam_api`'si Valve'ın 1 Ağustos'ta
   yeniden imzaladığı derleme, oyundaki 21 Temmuz tarihli). Windows DLL'i yalnız KERNEL32 + UCRT + `steam_api64.dll`
   ister. Klonda doğrulandı: `.gdextension`'a `macos.double.debug` gibi satırlar eklenince double motor double
   kütüphaneyi, tek motor eskisini seçiyor (en çok etiketi tutan satır kazanır,
   `core/extension/gdextension_library_loader.cpp:102`); ikisinde de `Steam` singleton'ı var, double motor pencereli
   İLK IŞIK'ı 600 kare çökmeden koştu. Kütüphaneler oyunun `addons/godotsteam/`'ine `*.double.*` satırlarıyla
   eklendi; tek hassasiyetli oyun eskisini yüklemeye devam ediyor.
2. ~~`build.sh`: `--double`'ı şablonlara ve Linux sunucusuna genişlet.~~ Yapıldı (5 Aralık 2026):
   `build.sh desktop --double` (macOS universal + Windows x86_64) ve
   `build.sh linux --linux-arch arm64 --release-only --double` (oda sunucusu). Şablonlar
   `export_templates/4.8.rc.double/` klasöründe (`core/version.h:67`), tek hassasiyetlilere dokunmaz; ikililerin
   sürüm dizesi `4.8.rc.double.blue_strait`. Klonda double araçla macOS dışa aktarımı: paket double GodotSteam'i
   içeriyor, uygulama 600 kare koştu, Steam yokken `SteamAPI_Init` başarısız olup oyun Steam'siz devam etti.
3. ~~Oyun tarafı.~~ Yapıldı, oyun artık iki motorda da çalışıyor (tam `game:test` tek ve double: 108 / 0):
   - `NetProtocol`: vektör ve bazlar float32'ye tam sığmıyorsa 64 bit gider (`T_VEC3D`, `T_VEC2D`, `T_BASISD`;
     tek hassasiyette bayt bayt aynı). Kendi jet bloğunda aynı değerin ikinci kopyası 3 baytlık `T_SAME` referansıyla
     gider (uçak, uçuş modelinin `pos`, `vel`, `basis`, `speed` kopyasını taşıyordu): tam blok tek 1028 → 974 B,
     double 1220 → 1100 B; FFA ilk paketi yine 1392 B MTU altında. Protokol sürümü 8. `data_hash` double motorda
     "precision=double" da karıştırır: farklı hassasiyetteki eşler el sıkışmada reddedilir.
   - Testler: kilit testinin fikstürü 0,001 → 0,01 m/s; Gece Şahini süre eşiği 5 → 4,5 dk (senaryo adımları iki
     motorda aynı, yalnız kaotik dalaş ve dönüş değişiyor); ağ oturumu top ateşlenene kadar 60 → en çok 120 sn.
   - `SIM_HASH` testlerde sabit değerle kıyaslanmıyor, depoda kayıtlı replay yok. Yerelde (video için) kaydedilmiş
     replay'ler double motorda farklı oynar.
4. ~~Geçiş günü.~~ Yapıldı (5 Aralık 2026): `build.sh` varsayılanı double (`--single` eski); oyunun `tools/godot.sh`'ı
   double aracı seçer (oyun `bd06a875`); double motorla `game:test` 108/0, `game:leaks` temiz; oda sunucusu `bd06a875`
   imajıyla güncellendi (protokol 8, geri dönüş `arm64-5028c0aa`), aynı commit'ten istemci internetten odaya girdi.
   İndirme sayfasındaki oyuncu paketleri henüz eski (protokol 7). Eski plan: `tools/godot.sh`'ın double aracı seçmesi, oda sunucusu imajının double şablonla yeniden
   kurulup sunucuya yüklenmesi, istemci dışa aktarımlarının double şablonla yapılması. Hepsi aynı anda: sim ve ağ
   farklı hassasiyetteki eşler arasında tutmaz (artık el sıkışma reddediyor).
5. **Motor hatası (5 Aralık 2026, düzeltildi):** upstream double derlemede kamera konumunu sahne verisine ters işaretle
   yazıyordu (`render_scene_data_rd.cpp` `split_double(-origin)`); `CAMERA_POSITION_WORLD` ve `INV_VIEW_MATRIX[3]`
   okuyan her shader yanlış konum alıyordu: art yakıcı alevi (kameradan ışın yürüten `plume.gdshader`) kayboluyor, zemin
   örtüsü (kameraya uzaklıkla solan) siliniyor, pist ışıkları büyüyordu; motorun kendi yükseklik sisi de etkileniyordu.
   Düzeltme: konum doğru işaretle yazılır, Forward+ ve Mobile vertex shader'ları çift-float çiftini çıkarır (işaret
   çevirmek kayıpsız). Tek ve double motorla `fx_review` (art yakıcı) ve `front_look_review` (zemin) kareleri birebir
   aynı. Upstream'e gönderilmez (ADR 0015).
6. Geçişten sonra: kokpit hilesinin (`cockpit_seat.gdshaderinc`, `prev_seat_*`) silinmesi, `game:test`,
   `game:leaks`, kokpit ölçümünün tekrarı ve gözle gölge kontrolü; troubleshooting notunun güncellenmesi.

### A2. Kameraya göreli render
- **Ne:** UE5'in "translated world space" yaklaşımı. Instance transform'ları ve ışık matrisleri GPU'ya gitmeden önce
  CPU'da (double) kameranın konumundan çıkarılır. View matrisinde yalnız dönüş kalır. Shader'lara yeni bir yerleşik
  `CAMERA_ORIGIN` verilir. Dünya koordinatı gereken shader `vertex + CAMERA_ORIGIN` ile alır ve hassasiyet kaybını
  yalnız orada, bilerek yaşar.
- **Dokunulacak yerler:** `render_forward_clustered.cpp` (instance verisi ve sahne UBO'su),
  `scene_forward_clustered.glsl` ve `_inc`, `light_storage` (gölge matrisleri), motion vector'ün önceki kare verisi,
  `shader_compiler` / `shader_types` (`CAMERA_ORIGIN`).
- **Kazanç:** kokpit ve motion vector hileleri silinir. Gölge adımı kökten çözülür. Harita boyutuna üst sınır kalmaz.
- **Risk:** orta. Upstream'in sık değişen dosyaları. Değişiklik tek bir proje ayarının arkasında tutulur
  (`rendering/blue_strait/camera_relative`), kapalıyken davranış upstream'le birebir aynı olur.
- **Bitti:** 40 km'de kokpit ve gölge titremesi ölçüm gürültüsü düzeyinde, hileler silinmiş, `game:test` ve
  `game:leaks` temiz.

---

## B. Gölge basamaklarını kademeli güncelleme
- **Neden:** yönlü ışığın bütün basamakları her karede yeniden kuruluyor, ayıklanıyor ve çiziliyor
  (`servers/rendering/renderer_scene_cull.cpp:2178` `_light_instance_setup_directional_shadow`, `:3268`). Önbellek
  ya da sıralı güncelleme yok. Bitki gölgesi tek başına ~1,1 ms (VADİ 30 m nehir ormanı).
- **Ne:** yakın basamak (0) her karede, uzak basamaklar sırayla 2–4 karede bir güncellenir. Güncellenmeyen basamak
  önceki karenin matrisi ve doku içeriğiyle kullanılır (matris ışığın atlas verisinde saklanır). Güneş ya da kamera
  bir eşiğin üstünde dönerse hepsi o karede güncellenir.
- **Dokunulacak yerler:** `renderer_scene_cull.cpp` (basamak kurulumu ve ayıklama), `light_storage` (basamak başına
  son matris), `render_forward_clustered.cpp` (gölge geçişini atlama). Ayar: ışık başına aralık.
- **Risk:** düşük. Yerel, kapalıyken davranış aynı.
- **Ölçüm:** VADİ 30 m ve CEPHE bot, `shadow_splits` 4. Hızlı dönüşte kayıtla gölge kayması kontrolü.
- **Bitti:** görünür hata olmadan GPU süresinde ölçülmüş düşüş.
- **Sonuç (5 Aralık 2026, `7cbceeda66`):** proje ayarı `rendering/lights_and_shadows/directional_shadow/
  far_cascade_update_interval` (varsayılan 1 = eski davranış). Basamak 0 her karede; uzak basamaklar sırayla N karede
  bir; kamera merkezi basamak yarıçapının %10'undan fazla kayarsa ya da ışık dönerse o basamak hemen güncellenir.
  Oyunda 3: çizim çağrısı 1814 → 1592, kare p50 ~0,4 ms iyi; hızlı uçuşta aralık 1'e göre PSNR medyan 42,5 dB,
  en kötü 37 dB (gözle fark yok).
- **Hata, oyunda kapatıldı (12 Aralık 2026):** aralık 3'te hızlı jetin kendi gölgesi gövdesinde saniyede 20 kez
  yanıp sönüyordu. Uzak basamaktaki jet 250 m/sn'de kare başına 4 m ilerler, iki kare eski gölge haritasının altından
  çıkar (menü filmi, 60 fps kayıt, oyunun `tools/flicker_map.py` ölçümü: tam 3 karelik periyot). Yukarıdaki PSNR
  ölçümü görmedi: oyuncunun jeti basamak 0'da, uzak basamaklara yalnız öbür jetler ve sinematik kameralar düşer.
  Oyun ayarı 1'e alındı (`game/project.godot`); kademeli güncelleme yalnız duran düşürenler için doğru. Yeniden
  açmadan önce: basamakta hareket etmiş bir düşüren varsa o kare zorla çizilmeli ya da aşağıdaki ayrım yapılmalı.
- **Sonraki adım (gerekirse):** dinamik ve statik gölge düşürenleri ayırmak (arazi, şehir ve ağaç uzak basamağa bir
  kez, jetler her karede üstüne). Kamera hızlı ilerlediği için kaydırmalı (clipmap tarzı) güncelleme gerekir.
  Karmaşıklığı yüksek, B'nin ölçümünden sonra karar verilir.

---

## C. Ölçekleyiciler
- **Bugün:** FSR 1, FSR 2.2 (`servers/rendering/renderer_rd/effects/fsr2.cpp`), MetalFX zamansal ölçekleyici
  (`metal_fx.cpp`), TAA. Ölçümünüze göre FSR 2 ve MetalFX tam çözünürlükte hız değil kalite aracı (+0,47 / +0,81 ms).
  Düşük uçta kaldıraç %50–67 ölçekle çizmek.
- **C1. FSR 3.1'in ölçekleyicisi (MIT):** FSR 2.2'den daha az titreme ve ghosting. `fsr2.cpp`'nin yanında yeni bir
  efekt olarak eklenir, ayar menüsünde ayrı seçenek. Çerçeve üretimi ayrı karar (gecikme).
- **C2. DLSS (Windows, NVIDIA):** Steam oyuncularının çoğu NVIDIA kullanıyor. Streamline SDK'sı D3D12 ve Vulkan
  sürücülerine bağlanır. Lisans koşulları (dağıtım ve atıf) entegrasyondan önce okunur.
- **C3. MetalFX ara kare (macOS 26+):** sahibin MacBook'undaki 15–30 fps için en doğrudan cevap. Savaş oyununda gecikme
  maliyeti ölçülür. Yalnız ayar olarak sunulur, varsayılan kapalı.
- **Risk:** orta. Yeni dosyalar ağırlıkta ama `RenderSceneBuffersRD` ve ayar seçimine dokunuluyor.
- **Bitti:** her biri için %50/%67 ölçekte kare süresi, kayıtla görüntü karşılaştırması (ince kablolar, jet kenarları,
  bulut kenarı, HUD altı).

### C1 sonucu: FSR 3.1 (5 Aralık 2026, `20610ce93a`)
- Ayrı seçenek yerine FSR 2.2'nin **yerine** geçti (FSR2 ve FSR3 kütüphaneleri aynı sembol adlarını kullanıyor, ikisi
  birlikte bağlanamıyor). Oyunda "fsr2" seçeneği ve `SCALING_3D_MODE_FSR2` artık FSR 3.1.4 çalıştırıyor; oyun kodu
  değişmedi. Kaynak: `thirdparty/amd-fsr3` (FidelityFX SDK 1.1.4, MIT), arka uç `effects/fsr3.cpp`.
- Ölçüm (M4 Pro, 1920×1080, ölçek 0,67, deterministik sahne, 600 kare): ölçekleyicinin GPU payı FSR 3.1 ~1,4 ms,
  FSR 2.2 ~1,4 ms (tekrarlar arası ±0,4 ms). 2× süper örneklemeli referansa PSNR: **FSR 3.1 34,69 dB**, FSR 2.2
  34,31 dB, FSR 1 33,34 dB. Metal ve Vulkan'da (MoltenVK) aynı. Oyunda CEPHE sahnesi temiz (gök, alev, arazi).
- Yan düzeltme: Godot `frameTimeDelta`'ya saniye veriyordu, FidelityFX milisaniye bekliyor (FSR'nin luma uyumu
  1000 kat yavaştı); artık milisaniye.
- Kalan: Windows'ta (Vulkan ve D3D12) gerçek bir PC'de görüntü ve süre; D3D12 yolu Mac'te denenemiyor.

### C2 planı: DLSS (Windows, NVIDIA RTX)
- **Ne gerekiyor:** NVIDIA DLSS Super Resolution SDK'sı (NGX, `nvsdk_ngx_*`; ya da Streamline). Lisans ücretsiz
  ama koşullu: dağıtımda NVIDIA'nın DLL'i (`nvngx_dlss.dll`) paketle gelir, atıf ve NVIDIA'ya bildirim istenir;
  entegrasyondan önce sahip okur ve kabul eder (SDK'yı indirmek bir lisans kabulü).
- **Motorda kanca var:** `RenderingDevice::driver_callback_add` (`servers/rendering/rendering_device.h:324`) graf
  içinde ham sürücü komut tamponuna erişip kaynakları doğru durumda veriyor. DLSS çağrısı buradan yapılır:
  Vulkan'da `NVSDK_NGX_VULKAN_EvaluateFeature`, D3D12'de `NVSDK_NGX_D3D12_EvaluateFeature`. Girdiler FSR ile aynı:
  renk, derinlik, hareket vektörü (render çözünürlüğünde), jitter, exposure, çıktı.
- **Adımlar:** (1) `effects/dlss.{h,cpp}`: `FSR3Effect` biçiminde `create_context` / `upscale`; NGX başlatma
  sürücü başına (Vulkan için gerekli instance/device eklentileri `NVSDK_NGX_VULKAN_RequiredExtensions` ile
  sürücünün eklenti listesine). (2) Yeni ölçekleme modu (`SCALING_3D_MODE_DLSS`), desteklenmiyorsa FSR 3.1'e düşer.
  (3) Oyunda Ayarlar → Ölçekleyici'ye "DLSS" (yalnız NVIDIA RTX'te görünür). (4) `build.sh windows` SDK'yı
  depodan değil masaüstündeki zip'ten alır (Steamworks gibi), DLL pakete kopyalanır.
- **Test:** Mac'te derlenip denenemez. RTX'li bir Windows PC'de: görüntü (ghosting, ince kablolar), %50/%67 süre,
  RTX olmayan kartta FSR'ye düşme.

---

## D. Fork gerektirmeyen görüntü işleri (oyun tarafı)

Bunlar `CompositorEffect` ve compute shader ile oyunda yapılır. Forkun merge yüzeyini büyütmez. Motor tarafında bir
eksik çıkarsa (ör. saydam nesnelere aerial perspective uygulamak) yalnız o eksik forka girer.

### D1. Fiziksel atmosfer
- **Neden:** 0–15 km irtifada uçan bir oyunda görüntünün yarısı gök ve hava perspektifi. Motorun "fog aerial
  perspective"i yalnız gök ışınımını mesafeye göre örnekliyor (`servers/rendering/renderer_rd/environment/sky.cpp:1046`).
  İrtifayla değişen saçılma yok.
- **Ne:** Hillaire 2020: transmittance, multi-scatter ve sky-view LUT'ları + aerial perspective froxel hacmi. LUT'lar
  compute ile güneş ya da irtifa değişince hesaplanır. Gök shader'ı (`world/sky/sky.gdshader`) sky-view LUT'unu
  okur. Opak sahneye derinlikten aerial perspective uygulanır.
- **Bitti:** şafak, öğle ve akşam `atmospheres.json` ön ayarları LUT tabanlı ve irtifa geçişi doğal. Maliyet ölçülmüş.

### D2. Bulutlarda zamansal yeniden kullanım
- **Neden:** bulutlar canvas shader'ında ışın yürütüyor (`world/clouds/clouds_march.gdshader`, YÜKSEK 64, ULTRA 128
  adım, yarım çözünürlük).
- **Ne:** compute'a taşı, her karede 4×4 bloğun bir pikselini yürüt, kalanını motion vector ile önceki kareden
  yeniden yansıt (Horizon ve UE yaklaşımı). Aynı bütçeyle çok daha fazla adım ve ışık örneği.
- **Bitti:** aynı ya da daha düşük GPU süresinde gözle daha iyi bulut, hızlı dönüşte ghosting kabul edilebilir.

### D3. `flight_core` GDExtension
- `native/flight_core` GDScript simden ~100 kat hızlı ve C ABI'si hazır. Oyunun ona geçmesi sahibin kararı. Geçerse
  fizik tikinin ~2 ms'sinin çoğu gider. A1 kalıcı olursa GDExtension double derlenir.

---

## E. Sonra

- **E1. Oda sunucusu:** `build_profile` ile kullanılmayan sınıfları (render, ses, editör dışı düğümler) atan arm64
  sunucu ikilisi. Daha az bellek ve daha hızlı açılış. Önce sunucunun bugünkü RSS'i ve açılış süresi ölçülür.
- **E2. Mobil:** 4.8'in `modules/texture_streaming` modülü (hangar 4K taramaları için VRAM) ve Metal VRS
  (rasterization rate map, `drivers/metal/rendering_device_driver_metal.cpp:439`) ile kenarlarda düşük gölgelendirme
  hızı. Gerçek cihaz ölçümüyle karar verilir.

## Upstream'i izle

Bunlar gelince yeniden değerlendirilir: Metal 4 sürücüsü, async compute, `RenderingDeviceGraph` değişiklikleri,
shader baker iyileştirmeleri, kameraya göreli render ya da large world coordinates önerileri. A2 ve C gibi maddeler
upstream'de benzeri çıkarsa bizimki bırakılıp onunki alınır.
