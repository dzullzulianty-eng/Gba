# MiniCraft 3D GBA — Tahap 1 (revisi)

Proyek homebrew GBA baru yang menjadi fondasi game sandbox bergaya Minecraft. Ini bukan ROM Minecraft resmi dan bukan modifikasi ROM game lain.

## Isi tahap 1

- Renderer terrain 3D bergaya voxel menggunakan ray-marching per kolom.
- Dunia contoh 48 × 48 sel dengan beberapa variasi ketinggian.
- Kamera orang pertama dengan bidang pandang sekitar 70°.
- Langit, awan kotak sederhana, rumput, permukaan batu, dan kabut jarak jauh.
- Berjalan maju/mundur, strafing, rotasi kamera, sprint, dan lompat.
- Render internal 120 × 80 yang diperbesar 2× dengan nearest-neighbour ke 240 × 160. Hasilnya tajam dengan piksel lebih besar, bukan smoothing blur.
- Tombol Start mengembalikan posisi pemain ke titik awal.

## Kontrol

| Tombol GBA | Fungsi |
|---|---|
| D-Pad atas | Maju |
| D-Pad bawah | Mundur |
| D-Pad kiri/kanan | Putar kamera |
| L / R | Geser kiri/kanan |
| B + arah | Sprint |
| A | Lompat |
| Start | Reset posisi dan arah kamera |

## Cara build menjadi ROM

Toolchain devkitPro devkitARM + libgba diperlukan. Setelah toolchain tersedia:

```sh
make
```

Hasil yang diharapkan: `minicraft3d_stage1.gba`.

Untuk menghapus hasil build:

```sh
make clean
```

## Catatan build dan pengujian

Paket ini menyediakan source dan Makefile. Lingkungan pembuatan saat ini tidak memiliki `arm-none-eabi-gcc`, `gbafix`, atau libgba, sehingga ROM final belum dapat dikompilasi atau diuji di emulator pada sesi ini. Kode juga perlu diuji di emulator GBA dan hardware untuk mengukur FPS serta memeriksa tampilan.

## Batasan tahap 1

- Terrain dirender sebagai permukaan bertingkat dengan tampilan blok; belum berupa setiap kubus individual yang bisa ditambang.
- Belum ada penghancuran/penempatan blok, inventori, crafting, musuh, air, gua, pohon detail, atau save dunia.
- Dunia contoh berukuran terbatas 48 × 48 sel.
- Resolusi layar GBA tetap 240 × 160. Upscale 2× hanya membuat pixel lebih besar pada resolusi asli, tidak menambah detail native.

## Struktur proyek

```text
MiniCraft_3D_GBA_Stage1/
├── Makefile
├── README_ID.md
├── CONTROLS.txt
└── source/
    └── main.c
```
