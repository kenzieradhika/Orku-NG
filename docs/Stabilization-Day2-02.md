# Day 02 #2 · Masa hidup objek dan penggunaan memori

30 Desember 2026 WIB · Basis `3bbca3ad947bc60fbb4f7b013836fe39b2ccf4cf`.

## Bukti sebelum dan sesudah

`tests/lifetime.py` mengompilasi tiap program menjadi ELF Linux x86-64 terpisah. Batas ruang alamat 64 MiB dan 32 descriptor berlaku pada executable. Keempat program lama keluar dengan status 1. Keempat program baru selesai dengan status 0 dan output yang diharapkan.

| Beban | Hal yang diperiksa |
| --- | --- |
| 2.000.000 pembaruan penghitung | Nilai akhir 2000000 dan salinan awal tetap 0 |
| 1.000.000 iterasi String, Record, List dan Option | Jumlah panjang teks 4000000 dan record lama tetap utuh |
| 2.000.000 blok try tanpa lemparan diikuti error bertingkat | Kedua catch masih menerima pesan yang sesuai |
| 258 permintaan HTTP loopback | Respons pertama tetap utuh, 128 panjang salah ditolak dan koneksi terakhir berhasil |

Pada pengukuran tambahan terhadap dua juta pembaruan penghitung, sampel VmHWM dari /proc mencapai 65.084 KiB sebelum proses lama gagal. Proses baru selesai dengan puncak teramati 284 KiB. Waktu pengambilan sampel dapat memengaruhi hasil. Angka ini khusus untuk program kecil tersebut.

Lima koneksi gagal per driver pada port lokal yang dicadangkan tanpa listener memperlihatkan kenaikan direct_opencount glibc dari 1 ke 5. Setelah perbaikan, hitungan tetap 1 untuk libpq dan libmariadb. Hanya pustaka yang dipakai ulang. Koneksi dan hasil query tetap dibersihkan per operasi. Tes menggunakan profil sementara.

## Keputusan dan batasan

- Compiler melacak penulisan keluar dari badan times dan each. Pada akhir iterasi yang memenuhi syarat, runtime menyimpan paling banyak satu nilai skalar di iterator lalu membersihkan alokasi sementara dalam blok memori yang sama. Iterator dan snapshot sudah ada sebelum penanda alokasi.
- Pemanggilan fungsi pengguna atau modul, penulisan lewat indeks atau field, beberapa binding luar, try, together dan loop bersarang membatasi optimasi. Nilai luar yang menyimpan pointer, perpindahan blok alokasi, REPL dan debugger memakai jalur konservatif. Jalur next dan break dapat melewati pembersihan akhir iterasi. Alokasi proses panjang di luar kasus yang diuji masih dapat bertambah.
- Frame penanganan exception yang dilepas digunakan kembali. Pesan error tetap terpisah. Buffer baca HTTP 1 MiB dilepas setelah pembacaan berhasil atau gagal. Hanya isi respons valid yang disalin ke arena. Header, request dan hasil yang sudah disalin masih menggunakan arena.
- Audit juga memeriksa penutupan file dan direktori, pelepasan hasil dan koneksi database serta pemisahan snapshot REPL. Tes mencakup rekursi, alias, nilai yang keluar dari loop, dan input terpotong. Pemeriksaan ini belum membuktikan semua jalur bebas kebocoran.

## Reproduksi

```sh
make clean
make -j4 test test-editor test-wasm test-portable vsix
cmp build/stage1 build/stage2
python3 tests/lifetime.py
python3 tests/databases.py
```

Lokal lulus 44 program Core, 55 regresi, 19 diagnostik, 102 program pustaka standar, 99 kasus Wasm dan pengujian portabel. Lihat Actions pada SHA terkait untuk emulator Android, runner OS dan database sementara.
