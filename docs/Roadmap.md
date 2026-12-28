# Menuju Orku 1.0

## Status pengembangan

Compiler utama masih menggunakan C++20. Backend ELF langsung tersedia di Linux x86-64. Compiler Core dalam Orku dapat membangun dirinya sendiri dengan target CommonJS. Status pengembangan dan versi rilis dicatat terpisah.

| Tahap | Bukti yang tersedia | Pekerjaan yang tersisa |
|---|---|---|
| alpha.5 | Sistem tipe awal, pola enum, metode melalui fungsi, optimasi frame, tes paritas | Perluas pengujian generik, pola dan kompatibilitas |
| alpha.6 | Interpreter dan ELF mendukung tugas dan penanganan error, termasuk pemulihan setelah gagal | Perluas pengujian batas sumber daya di lingkungan Linux berbeda |
| alpha.7 | [CLI, debugger, LSP, katalog lokal berversi](DeveloperTools.md) | Pengujian UI editor, distribusi daring, resolusi dependensi transitif |
| alpha.8 | [API lokal, routing, middleware, JSON bertipe, template, SQLite, migrasi, CRUD record](Web.md), [HTTPS, autentikasi bearer dan WebSocket](Transport.md), [relasi SQLite dan adaptor PostgreSQL serta MySQL](Databases.md) | Uji server PostgreSQL dan MySQL nyata, dukungan native |
| alpha.9.1 | Linux x86-64 dan [44 kasus Core WebAssembly di Node.js](WebAssembly.md) | Perluas runtime Wasm dan tes browser |
| alpha.9.2 | [CLI portabel](Portable.md) lulus di Linux x86-64, Linux ARM64 dan Windows x64 | Backend native untuk aplikasi ARM64 dan Windows |
| alpha.9.3 | [macOS Intel, Apple Silicon dan Android x86-64](Portable.md) lulus, build Android ARM64 berhasil | Eksekusi perangkat Android ARM64 |
| beta.1 | [Compiler Core dalam Orku](SelfHosting.md), tiga generasi identik, 44 kasus spesifikasi dan 20 regresi lulus | Paritas fitur lanjutan dan diagnostik, optimasi memori |
| beta lanjutan | Belum terverifikasi | Perluas bootstrap ke runtime dan pengelola paket |
| 1.0 | Draf Core dan pengujian otomatis | Bekukan spesifikasi dan ABI, verifikasi kompatibilitas, audit stabilitas, ukur performa dan memori, uji instalasi bersih dan artefak distribusi |

## Runtime native alpha.6

`tests/runtime.py` memeriksa tugas dan error pada ELF mandiri dengan PATH kosong. Pengujian mencakup pemulihan dari 3.000 kegagalan dalam batas ruang alamat 8 MiB, 40 kelompok tugas berurutan dengan batas 8 deskriptor, dan satu kelompok dengan 16 tugas. Uji dua tugas yang saling menunggu melalui berkas penanda memeriksa eksekusi bersamaan tanpa menetapkan target kecepatan. Lihat [kontrak runtime](Toolkit.md#perilaku-executable-linux-x86-64).

## Fitur alpha.5

Jalankan dari direktori repo setelah `make`.

```sh
./orku run examples/order.ork
./orku build examples/order.ork -o build/order
./build/order
```

Keduanya mencetak nama produk, status pembayaran, total 20000, lalu total 17500 setelah kupon.

- `struct Pesanan { harga Int }` setara dengan deklarasi record `type`. Panggilan `p.total(4)` diterjemahkan menjadi `total(p, 4)`. Modul bawaan yang diimpor tetap diprioritaskan. Resolusi menggunakan nama fungsi yang unik, tanpa overload.
- `enum Status { Baru, Lunas, Batal }` mendefinisikan tipe nominal. `Status.Lunas` memiliki tipe Status. Perbandingan kesamaan memerlukan tipe enum yang sama. Varian belum menyimpan payload.
- `check` dapat menghilangkan cabang `_` jika seluruh varian enum sudah tercakup. Pola duplikat memicu E102, pola yang belum lengkap memicu E203. Untuk tipe lain cabang `_` tetap wajib.
- `pertama[T](data: [T]): T -> data[0]` menggunakan satu parameter tipe. Tipe konkret ditentukan dari argumen pemanggil. Semua kemunculan T harus cocok, termasuk dalam list, Option dan hasil. Badan generik eksplisit diperiksa ketika ada pemanggilan dengan tipe konkret. Generik record belum tersedia.
- `kupon: Option[Int] := none()` menyatakan tidak ada nilai. Gunakan `kupon = some(2500)`, `present(kupon)` dan `valueOr(kupon, 0)`. Nilai cadangan tetap dievaluasi. `none()` memerlukan konteks tipe. Nama Option, some, none, present dan valueOr sekarang dipakai bawaan.
- REPL dapat menampilkan nilai Option. Di program biasa, gunakan present atau valueOr sebelum mencetak.

## Verifikasi

`make selfhost` membangun compiler Beta.1, memeriksa reproduksibilitas dan menjalankan tes dengan Node.js.

`make test test-editor` menguji Core, regresi, ELF, backend, REPL, toolkit, sistem tipe, Seed dan logika ekstensi. `tests/core_types.py` membandingkan interpreter dengan ELF, menguji kesalahan statis, dan memeriksa status sesi setelah masukan salah. `tests/backend.py` menjalankan regresi alokasi dengan batas ruang alamat 8 MiB.

`python3 tools/measure.py --runs 7` mengukur median waktu proses dan jumlah minor page fault untuk penjumlahan 1 sampai 10000. Pengukuran ini mencakup waktu mulai proses. Angka page fault tidak setara dengan konsumsi RAM. Bandingkan pada mesin dan beban kerja yang sama.

Optimasi memadatkan slot setelah penghapusan kode mati. Untuk ekspresi `when false { out 1 / 0 }` diikuti `out 2 + 3 * 4`, IR awal memakai 9 slot dan hasil pemadatan memakai 1. Contoh pesanan tetap memakai 35 slot di fungsi utama. Tidak semua program menghemat memori.
