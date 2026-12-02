# MiniCraft 3D GBA — Tahap 2

Tahap 2 mengembangkan terrain tahap 1 menjadi **dunia voxel 3D berbasis kubus individual**. Renderer memakai ray-casting 3D DDA: setiap pixel pada resolusi internal menelusuri sel voxel hingga menemukan blok pertama.

## Fitur baru

- Blok individual: rumput, tanah, batu, kayu, dan daun.
- Dunia voxel contoh 32 × 16 × 32.
- Lapisan bawah permukaan: grass di atas, dirt di bawahnya, stone lebih dalam.
- Enam pohon sederhana dengan batang kubus dan mahkota daun bertingkat.
- Sisi blok diberi pencahayaan berbeda serta variasi warna pixel-art.
- Kabut jarak jauh dan langit biru dengan awan/matahari sederhana.
- Kamera First Person, putar 360°, berjalan, strafing, sprint, dan lompat dipertahankan.
- Collision dasar: batas dunia, beda tinggi maksimal satu blok, dan penghalang pohon.
- Tombol Start mengembalikan pemain ke posisi awal.
- Resolusi internal 60 × 40 diperbesar 4× nearest-neighbour menjadi 240 × 160.

## Kontrol

| Tombol GBA | Fungsi |
|---|---|
| D-Pad atas / bawah | Maju / mundur |
| D-Pad kiri / kanan | Putar kamera |
| L / R | Geser kiri / kanan |
| B + arah | Sprint |
| A | Lompat |
| Start | Reset posisi dan arah kamera |

## Build ROM

Perlu devkitPro devkitARM dan libgba. Dari terminal dalam folder proyek:

```sh
make
```

ROM yang diharapkan: `minicraft3d_stage2.gba`.

Bersihkan hasil build:

```sh
make clean
```

## Status pengujian

Source telah diperiksa secara sintaks menggunakan header stub host untuk memeriksa struktur C. Toolchain target `arm-none-eabi-gcc`, `gbafix`, dan libgba tidak tersedia dalam sesi pembuatan ini, jadi ROM belum dikompilasi dan belum diuji pada mGBA atau hardware GBA. Performa renderer ray-casting harus diukur di emulator; resolusi internal 60 × 40 dipilih untuk membatasi jumlah ray pada CPU GBA.

## Batasan Tahap 2

- Dunia contoh terbatas dan dibuat deterministik; belum procedural infinite world.
- Blok belum bisa dihancurkan atau dipasang. Sistem interaksi blok direncanakan pada Tahap 3.
- Belum ada inventori, crafting, air, gua, musuh, survival, save/load, atau audio.
- Blok dan variasi tekstur dibuat prosedural dari kode, bukan file texture eksternal.
- Ini game homebrew terinspirasi sandbox voxel, bukan port Minecraft resmi.

## Struktur proyek

```text
MiniCraft_3D_GBA_Stage2/
├── Makefile
├── README_ID.md
├── CONTROLS.txt
├── VERSION.txt
├── source/
│   └── main.c
└── previous_stage1/
    ├── README_STAGE1.md
    └── source/
        └── main_stage1.c
```
