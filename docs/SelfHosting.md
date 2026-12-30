# Membangun Orku dengan Orku

Bootstrap awal memakai Linux x86-64 little-endian. Untuk generasi compiler WASI dan cross-build, ikuti [panduan portabel](Portable.md). Semua source compiler dan runtime aktif berada di direktori `selfhost/`. Versi pembanding C++ tersedia di riwayat sebelum migrasi.

## Rantai bootstrap

1. Make merangkai modul compiler dan runtime dari daftar COMPILER dan RUNTIME. Urutan file tercantum di Makefile. File compiler gabungan berakhir dengan pemanggilan main.
2. Make membuka seed Linux dari gzip dan Base64, kemudian memeriksa SHA-256 terhadap SEED_SHA. Hash mendeteksi perubahan byte terhadap nilai yang dicatat dalam checkout yang sama. Kepercayaan pada checkout dan asal seed tetap diperlukan.
3. Seed mengompilasi source compiler dan source runtime menjadi stage1. Stage1 melakukan hal yang sama untuk stage2. Make membandingkan seluruh byte sebelum memasang CLI. PATH kosong selama kedua kompilasi.
4. Tes menjalankan bootstrap sekali lagi dari direktori terpisah. Tes juga mengubah source compiler dan runtime secara bergantian, menjalankan hasilnya, memulihkan keduanya dan membandingkan kembali semua byte.

Seed awal proyek diturunkan lewat penerjemah sementara berbasis parser C++ versi sebelumnya. Setelah compiler System dapat mengompilasi dirinya, generasi berikutnya dibangun dengan Orku. Seed di repo berasal dari versi self-host sebelumnya. Identitas byte diperiksa antara stage1 dan stage2. Ini tetap bootstrap berbasis binary. Untuk menguji perubahan baru dengan compiler tepercaya yang sudah ada, jalankan dari root repo dengan nama tujuan baru.

```sh
make build/compiler.ork build/runtime.ork
./orku bootstrap build/compiler.ork build/runtime.ork build/first
./build/first bootstrap build/compiler.ork build/runtime.ork build/second
cmp build/first build/second
```

Ganti seed hanya setelah hasil stabil, tes lulus dan perubahan source ditinjau. Simpan seed sebelumnya untuk reproduksi versi lama. Pengemasan memakai gzip -n agar timestamp dan nama file tidak ikut berubah.

## Dua profil

Core adalah profil biasa. System adalah subset tingkat rendah yang dipilih dengan `use system` atau oleh perintah bootstrap. System menggunakan word bertanda 64-bit, parameter lokal yang dapat diubah, alamat string dengan terminator nol, cabang, loop dan fungsi. Nilai kembali tanpa give bernilai nol. Urutan argumen dari kiri ke kanan. Compiler menyimpan alamat stack proses asli di r15 dan memanggil fungsi dengan parameter di stack. Instruksi intrinsik mencakup akses byte dan word, pengujian overflow, operasi SSE2, stack awal dan syscall. System tidak menjamin keamanan akses memori.

```ork
use system

ptr := alloc(64)
store(ptr, 42)
out load(ptr)
release(ptr, 64)
```

Runtime dikompilasi dari source Orku saat bootstrap dan ketika membangun aplikasi. Image menyimpan salinan teks runtime agar compiler dapat membangun program berikutnya tanpa file pendamping. ELF memiliki segmen kode RX, halaman data RW dan stack tanpa izin eksekusi.

Pada ELF Core Linux x86-64, runtime membaca batas lunak stack melalui `getrlimit(RLIMIT_STACK)` saat proses dimulai. Jika batas tidak terhingga, runtime memakai anggaran 8 MiB seperti VM portabel. Jika syscall gagal, perkiraannya 1 MiB. Runtime memperhitungkan argumen dan lingkungan serta menyisakan ruang untuk penanganan error. Sebelum menyentuh variabel lokal, fungsi Core memeriksa posisi stack. Pelampauan batas menghasilkan `R304` yang dapat ditangkap dengan `catch`. Kedalaman yang muat bergantung pada ukuran frame. Pemeriksaan ini tidak mencakup kode System atau stack internal pustaka host.

## Batas alpha

- Sumber dan pembacaan file berukuran kurang dari 1 MiB. Prompt menerima baris kurang dari 65535 byte. String memakai terminator NUL. Buffer kode dibatasi 16 MiB dan arena compiler 64 MiB.
- Runtime Core memakai arena bertahap dan menyalin koleksi untuk menjaga semantik nilai. Alokasi Core dilepas oleh kernel pada akhir proses. Belum ada pengumpulan sampah selama proses panjang. Profil System menyediakan alloc dan release eksplisit.
- Pemeriksa Core melakukan sebagian pemeriksaan ketika menurunkan operasi. Beberapa kesalahan tipe, anggota record, dan nilai generik baru terdeteksi saat berjalan. Fungsi dapat memanggil fungsi yang dideklarasikan belakangan dalam unit yang sama. Letakkan tipe sebelum tanda tangan fungsi yang memakainya. Akurasi kolom diagnostik, validasi Unicode, operasi unsigned penuh, serta semua batas numerik belum setara dengan seluruh draf.
- Format ir merupakan jejak penurunan operasi. Pengoptimalan saat ini mencakup pelipatan ekspresi integer kecil, sebagian literal Float, Bool, dan String serta cabang literal false tertentu. Format slot IR alpha.3 tidak dipertahankan.
- CLI dan program yang dihasilkan tidak menyediakan sandbox. Hanya jalankan kode tepercaya. Pengujian native membandingkan build dengan run yang kini berbagi backend. Hasil uji spesifikasi dan regresi memiliki ekspektasi tersendiri.
