# MiniCraft 3D GBA — Tahap 3

Tahap 3 menambahkan **interaksi blok** di atas dunia voxel 3D Tahap 2. Fondasi renderer DDA, dunia 32 × 16 × 32, material, pohon, kamera, dan pergerakan tetap dipertahankan.

## Fitur Tahap 3

- Menargetkan blok dengan crosshair di tengah layar.
- Raycast target 3D dari posisi kamera, hingga jarak sekitar 6 blok.
- Crosshair berubah hijau saat ada blok pada garis bidik.
- Menambang/menghancurkan satu blok per tekan kombinasi tombol.
- Memasang blok pada sel kosong yang bersebelahan dengan blok sasaran.
- Hotbar lima material: rumput, tanah, batu, kayu, dan daun.
- Tombol Select memilih material berikutnya.
- Surface map dihitung ulang saat blok tanah/batu/rumput diubah agar tinggi tanah ikut menyesuaikan.
- Pencegahan pemasangan blok tepat di dalam ruang tubuh pemain.
- Kamera dapat melihat ke atas/bawah dengan kombinasi L + D-Pad atas/bawah.

## Kontrol GBA

| Tombol | Fungsi |
|---|---|
| D-Pad atas/bawah | Maju / mundur |
| D-Pad kiri/kanan | Putar kamera kiri / kanan |
| L tanpa D-Pad atas/bawah | Geser kiri |
| R | Geser kanan |
| L + D-Pad atas/bawah | Lihat ke atas / bawah |
| B + arah gerak | Sprint |
| A | Lompat |
| Select | Pilih material hotbar berikutnya |
| Select + L | Hancurkan blok yang ditargetkan |
| Select + R | Pasang blok terpilih pada sisi blok sasaran |
| Start | Reset posisi dan arah kamera |

**Tips:** arahkan crosshair pada blok. Gunakan L + D-Pad atas/bawah untuk mengarahkan bidikan ke tanah atau bagian atas pohon. Tekan Select+L untuk menambang; arahkan ke sisi blok lalu tekan Select+R untuk memasang blok yang dipilih.

## Build ROM

Diperlukan devkitPro devkitARM, libgba, dan `gbafix`.

```sh
make
```

Output yang diharapkan: `minicraft3d_stage3.gba`.

```sh
make clean
```

## Struktur

```text
MiniCraft_3D_GBA_Stage3/
├── Makefile
├── README_ID.md
├── CONTROLS.txt
├── CHECKS.txt
├── VERSION.txt
├── source/main.c
├── tests/
│   ├── include/gba.h
│   └── target_interaction_test.c
├── previous_stage2/
│   ├── README_STAGE2.md
│   └── source/main_stage2.c
└── previous_stage1/
    └── ...
```

## Uji host yang dapat diulang

Pada komputer/Linux yang memiliki GCC:

```sh
gcc -std=gnu11 -O2 -Wall -Wextra -Werror -fsyntax-only \
  -Itests/include source/main.c

gcc -std=gnu11 -O2 -Wall -Wextra -Werror \
  -Itests/include tests/target_interaction_test.c -lm \
  -o /tmp/minicraft_stage3_test
/tmp/minicraft_stage3_test
```

Tes kedua menguji raycast sasaran, mining, dan pemasangan blok tetangga. Header `tests/include/gba.h` hanya stub API untuk pengujian host, bukan pengganti libgba.

## Status verifikasi

- Source C lolos pemeriksaan sintaks GCC host dengan `-Wall -Wextra -Werror`.
- Unit test host lolos: raycast menemukan blok yang benar, mining mengosongkan sel, dan placement memasang blok terpilih di sel tetangga.
- ROM target belum dikompilasi menggunakan devkitARM pada sesi ini; belum diuji di mGBA atau perangkat GBA. Karena itu, ZIP ini adalah proyek sumber, bukan ROM `.gba` siap dimainkan.

## Batasan

- Tidak ada jumlah inventori atau stack material; itu direncanakan pada Tahap 4.
- Tidak ada crafting, save/load, survival, monster, air, suara, atau dunia tanpa batas.
- Blok ditempatkan sebagai blok voxel; belum ada animasi tangan atau efek pecahan.
- Renderer 60 × 40 diperbesar 4× ke 240 × 160 untuk kebutuhan performa; fps aktual harus diuji di emulator.
- Proyek homebrew ini terinspirasi sandbox voxel, bukan Minecraft resmi.

## Membuat ROM `.gba` melalui GitHub Actions (bisa dari HP Android)

Paket sumber ini belum menyertakan ROM hasil build. Agar mendapat file yang bisa dibuka di John GBA Lite:

1. Ekstrak ZIP di Android.
2. Buat repository baru di GitHub melalui browser/aplikasi GitHub.
3. Unggah **isi folder proyek** ke repository (termasuk folder tersembunyi `.github/workflows`). Pastikan file `Makefile`, folder `source`, dan `.github` berada di akar repository.
4. Buka tab **Actions** repository. Jalankan workflow **Build MiniCraft 3D GBA** dengan tombol **Run workflow**, atau tunggu build otomatis setelah push.
5. Jika workflow sukses, buka hasil run dan unduh artifact `MiniCraft_3D_GBA_Stage3_ROM`.
6. Ekstrak artifact ZIP. Di dalamnya terdapat `minicraft3d_stage3.gba`.
7. Buka John GBA Lite → pilih file `.gba` tersebut. Jangan membuka ZIP proyek atau artifact ZIP langsung sebagai game.

Jika workflow gagal, buka log langkah **Build GBA ROM** dan kirim screenshot/pesan error agar Makefile atau source dapat diperbaiki.

## Catatan kompatibilitas

- Workflow menggunakan image Docker `devkitpro/devkitarm` yang menyediakan toolchain devkitARM untuk membangun ROM GBA.
- File `.gba` baru dapat dinyatakan siap setelah workflow selesai sukses dan artifact ROM berhasil diunduh.
- Belum ada klaim pengujian gameplay di John GBA Lite; setelah ROM terbentuk, lakukan uji awal untuk memastikan layar, kontrol, dan performa.
