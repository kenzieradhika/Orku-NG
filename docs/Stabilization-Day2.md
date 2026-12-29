# Hari kedua · 30 Desember 2026 WIB

Basis `8d76a198d93f509b5d7d78f4b0851b67afaa7b73`. Lingkup terbatas pada kontrak Core yang sudah ada, runtime, diagnostik dan tes. Tidak ada fitur, dependensi, atau perubahan seed.

## Alokasi iterator

Sebelumnya `advanceIter` membuat objek Int 24 byte pada setiap langkah `times`, walaupun loop hanya memeriksa apakah iterasi berlanjut. Kini iterator mengembalikan penanda yang sudah ada. Untuk list, iterator membaca elemen dari salinan yang sudah diperiksa batasnya. Untuk Range, penghitung tidak bertambah lagi setelah mencapai batas atas.

Program ukur Linux x86-64 berikut dikompilasi dengan kedua versi dan dijalankan sebagai ELF terpisah.

```orku
2000000 times {}
out 42
```

Median lima kali eksekusi. Memori diambil dari VmHWM di /proc setiap sekitar 1 ms sehingga puncak sesaat bisa terlewat. Waktu CPU menjumlahkan user dan system dari getrusage. Perbandingan ini hanya berlaku untuk beban kecil tersebut.

| Pengukuran | Sebelum | Sesudah |
| --- | ---: | ---: |
| Memori fisik puncak teramati pada executable | 46.988 KiB | 284 KiB |
| Waktu CPU executable | 98,8 ms | 17,6 ms |
| Memori fisik puncak teramati saat kompilasi | 2.288 KiB | 2.296 KiB |
| Waktu CPU kompilasi | 18,6 ms | 15,3 ms |

Tes terpisah di `tests/stability.py` menjalankan tiga juta iterasi dengan batas ruang alamat 64 MiB. Sebelumnya status 1, kini status 0 dengan keluaran 42. Arena umum tetap hidup sampai proses berakhir. Objek yang dibuat isi loop dan nilai Range yang bisa disimpan pengguna masih dapat menambah konsumsi memori.

## Pemeriksaan compiler

- Tolak operand Bool untuk penjumlahan, pengurutan dan minus unary. Cek kedua operand logika secara statis tanpa mengeksekusi sisi yang dilewati. Tolak modulo Float.
- Validasi tipe sumber times dan each, indeks baca dan tulis, serta literal prompt ask. Program yang sebelumnya menerima tipe salah kini dapat menghasilkan E200. Gunakan Int untuk jumlah dan indeks, Bool untuk logika dan literal String untuk prompt.
- Laporkan E010 beserta posisi saat input berakhir di tengah ekspresi, blok, kurung, list, indeks atau prompt.
- Uji 44 program Core dan 47 regresi, termasuk batas Int minimum dan underflow u64. Periksa 18 diagnostik hingga kolom dan teksnya. Uji tambahan dengan seed tetap membandingkan 572 ekspresi dan 28 operasi overflow per jalur native dan portabel x64 di Linux.

## Reproduksi

```sh
make clean
make -j4 test test-editor test-wasm test-portable vsix
cmp build/stage1 build/stage2
python3 tests/stability.py
python3 tests/stability.py build/orku-android-x64
```

Gunakan Actions pada SHA terkait untuk pengujian OS lain, emulator Android dan database sementara. Angka lokal di atas tidak membuktikan kesetaraan kinerja atau keamanan memori dengan bahasa lain.
