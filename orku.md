# Orku • Panduan kerja kontributor dan agen AI

Baca panduan ini sebelum mengubah repository. Mulai dari [README](README.md) untuk penggunaan sehari-hari dan [SelfHosting](docs/SelfHosting.md) untuk rantai bootstrap. [Spesifikasi awal](docs/Orku-v0.1.md) adalah dokumen rancangan. Jika perilaku aktual berbeda, catat selisihnya dan tulis tes sebelum mengubah perilaku publik.

## Stabilisasi 30 hari

**29 Desember 2026 sampai 27 Januari 2027, inklusif, waktu Jakarta.** Selama periode ini, jangan menambah fitur. Aturan ini berlaku bagi kontributor dan agen AI, termasuk saat meninjau PR lama. Tunda sintaks, API, modul, opsi CLI, backend, dan target platform baru. Catat ide untuk dibahas setelah evaluasi stabilitas.

Sebelum mengubah kode, tunjukkan perilaku yang sudah dijanjikan dan cara mereproduksi masalahnya. Tambahkan tes yang gagal sebelum perbaikan dan lulus sesudahnya. Untuk pekerjaan dokumentasi atau pengujian, sebutkan kesenjangan yang ditutup. Pisahkan usulan fitur dari perbaikan dan jangan merge bagian fitur selama periode ini.

| Periode | Fokus pada perilaku yang sudah ada | Bukti yang dicatat |
| --- | --- | --- |
| 29 Des – 4 Jan | Diagnostik, crash, konsistensi parser dan tipe | Input minimum, lokasi error, status keluar dan tes regresi |
| 5–11 Jan | Memori runtime, sesi REPL panjang, file dan proses | Penggunaan memori dan descriptor sebelum dan sesudah pada beban yang sama |
| 12–18 Jan | Kesetaraan hasil native, Wasm dan platform yang tersedia | SHA yang diuji, keluaran, status keluar dan hasil tiap runner |
| 19–25 Jan | Bootstrap bersih, web, database, dokumentasi dan contoh | Perbandingan byte, hasil tes integrasi dan perintah reproduksi |
| 26–27 Jan | Tinjau kesiapan rilis | Daftar regresi tersisa, risiko, platform belum teruji dan keputusan untuk tiap penghambat |

Dahulukan risiko kehilangan data, crash dan hasil kompilasi yang salah kapan pun ditemukan. Cantumkan alasan perubahan tetap dalam lingkup stabilisasi pada setiap PR. Catat job tertunda atau dibatalkan secara terpisah dari hasil lulus.

## Tujuan bahasa

Orku ditujukan untuk orang yang baru belajar sekaligus pengembang yang perlu mengendalikan sistem. Core menyediakan sintaks ringkas dan pengecekan tipe. System memberi akses memori dan syscall untuk membangun compiler dan runtime. Linux x86-64 menjadi platform bootstrap. Periksa [cakupan target portabel](docs/Portable.md) sebelum menjanjikan dukungan platform.

Utamakan pesan error yang bisa ditindaklanjuti, hasil build yang bisa direproduksi, dan contoh kecil yang bisa dijalankan. Target jangka panjang mencakup komputasi numerik, AI, sistem operasi, robotika, dan perangkat lunak jaringan. Jangan mengklaim dukungan platform atau performa yang belum dibuktikan.

## Aturan wajib

1. Tulis compiler, runtime, backend, dan implementasi modul bahasa dalam Orku. Jangan memasukkan compiler C++, transpiler PHP, atau linker eksternal ke jalur build. Pertahankan ELF statis untuk Core biasa.
2. Dokumentasikan setiap dependensi sistem dan aktifkan hanya bila modulnya dipakai. Gunakan pustaka standar yang teruji untuk TLS. Jangan menulis protokol kriptografi sendiri.
3. Pertahankan kompatibilitas source, kode error, exit status, serta urutan efek samping. Perubahan yang memutus kompatibilitas harus menyertakan alasan, contoh migrasi, dan tes.
4. Jangan menghapus tes yang gagal untuk membuat CI hijau. Bila kontrak berubah, jelaskan kontrak lama dan baru serta tambah pemeriksaan pengganti yang membuktikan perilaku baru.
5. Jaga perubahan orang lain. Jangan force push, menulis ulang riwayat yang sudah terbit, atau menyertakan token, sertifikat privat, isi database, maupun hasil build lokal.
6. Perlakukan program System sebagai kode tepercaya dengan hak proses penuh. Gunakan direktori sementara, loopback, sertifikat uji, dan database sementara. Jangan gunakan data produksi.
7. Perubahan seed harus menyertakan asal compiler, checksum lama dan baru, alasan perubahan, serta bukti bootstrap berulang. Minta tinjauan khusus untuk seed dan ABI.

## Pemeriksaan berkala

| Kapan | Apa yang harus dikerjakan |
| --- | --- |
| Saat mulai | Jalankan `git fetch origin --prune`, `git status --short`, `git log -10 --oneline --decorate`. Baca PR terbuka dan cek pekerjaan yang sama. Catat SHA awal. |
| Setelah tiap kelompok perubahan | Jalankan tes paling dekat dengan perubahan. Reproduksi bug sebelum perbaikan. Bandingkan `check`, `run`, dan executable di direktori sementara. |
| Setiap 30 menit selama pekerjaan aktif | Periksa kembali branch tujuan, PR terkait, komentar review, dan CI. Bila basis berubah, integrasikan dengan aman dan ulangi tes terdampak. |
| Sebelum setiap commit | Tinjau `git diff --cached` dan `git diff --cached --check`. Pastikan nomor berikutnya masih tersedia dan deskripsi sesuai diff. |
| Sebelum membuat atau memperbarui PR | Ambil ulang keadaan remote. Periksa `git diff --check origin/main...HEAD` dan daftar file. Jalankan rangkaian bersih di bawah. Laporkan setiap tes yang belum berjalan. |
| Sebelum merge | Cocokkan SHA terakhir dengan SHA yang diuji, pastikan CI hijau, tidak ada konflik, dan komentar penghambat selesai. Jika ada commit baru, ulangi pemeriksaan. |
| Setelah merge | Periksa SHA remote, status CI main, dan hasil program contoh. Bila gagal, hentikan perubahan lanjutan dan buat perbaikan atau revert bernomor. |

## Nomor dan deskripsi perubahan

Pakai satu urutan proyek untuk setiap commit baru, PR baru, dan merge commit. Format judul `[ORKU-NNNN] Kata kerja dan hasil spesifik`. Nomor PR otomatis GitHub tetap dicantumkan sebagai referensi terpisah. Fast-forward menuju commit yang sudah bernomor tidak membuat nomor baru.

1. Baca judul commit di seluruh branch dengan `git log --all --format=%s` dan daftar PR terbuka maupun tertutup. Ambil nomor terbesar yang sudah dipakai, lalu tambah satu. Periksa ulang tepat sebelum menerbitkan perubahan.
2. Bila dua pekerjaan mengambil nomor yang sama, ubah nomor pekerjaan yang belum dipublikasikan. Jangan mengubah riwayat publik. Catat koreksi jika terjadi benturan setelah publikasi.
3. Setiap commit, PR, dan merge memerlukan uraian. Sebutkan masalah, perilaku yang berubah, file atau modul terkait, tes yang dijalankan beserta hasilnya, serta risiko. PR dan merge juga menyebutkan nomor perubahan terkait dan cara membatalkan perubahan.
4. Untuk PR bertumpuk, tinjau dari dependensi paling bawah. Bila implementasi lama digantikan oleh port native, gunakan pohon hasil port yang telah diuji dan pertahankan hubungan dengan commit asal. Periksa kembali agar source lama tidak ikut masuk.

Contoh format yang harus diisi dengan data aktual sebelum dikirim.

```text
[ORKU-NNNN] Perbaiki lokasi error impor bertingkat

Masalah
Lokasi error menunjuk file pemanggil.

Perubahan
Jelaskan perubahan compiler dan dampaknya pada editor.

Verifikasi
Cantumkan SHA, perintah, hasil yang diharapkan, hasil aktual, dan tes tertunda.

Risiko dan pemulihan
Sebutkan perilaku yang mungkin berubah dan commit yang perlu di-revert.
```

## Perintah verifikasi

```sh
make clean
make test
make test-wasm test-portable
make test-editor vsix
cmp build/stage1 build/stage2
./orku check examples/order.ork
./orku run examples/order.ork
./orku build examples/order.ork -o build/order
./build/order
readelf -lW build/order
python3 benchmarks/native.py
```

Contoh pesanan harus mencetak empat baris berupa `Buku`, `Sudah dibayar`, `20000`, dan `17500`. ELF Core harus bebas dari INTERP, DYNAMIC, dan segmen RWE. Untuk perubahan web, database, atau ABI, jalankan juga `make test-live-db` dengan dua database sementara atau periksa hasil langkah yang sama di CI. Tes koneksi gagal tidak menggantikan tes query yang sukses.

## Peta pengerjaan

| Area | Lokasi dan tes utama |
| --- | --- |
| Lexer, compiler, IR dan ELF | `selfhost/compiler.ork`, `core.ork`, `types.ork`, `abi.ork` dan tes backend, selfhost, core_types |
| Target portabel | Modul wasm, wasi, portable, arm64, pe, macho dan adapter OS di selfhost. Jalankan tes frontend, wasm, portable, platform_cli dan CI Android |
| Nilai, memori dan tugas | `selfhost/values.ork`, `runtime.ork`, `control.ork`, `tasks.ork` dan tes runtime |
| Pustaka standar | `selfhost/imports.ork`, `stdlib.ork`, `files.ork`, `codecs.ork`, `json.ork` dan tes stdlib |
| CLI, proyek dan editor | Modul project, packages, repl, devtools, direktori `editors/vscode` dan tes projects, repl, lsp |
| Web dan database | Modul http, web, transport, sqlite, database dan tes web, transport, databases, live_databases |

## Prioritas berikutnya

- **P0** — Batasi pertumbuhan arena pada proses panjang. Tambahkan pengukuran RSS pada sesi REPL besar dan uji pemulihan setelah alokasi gagal.
- **P0** — Perketat pemeriksaan tipe koleksi, record, dan generik sebelum eksekusi. Tambah tes negatif untuk setiap tipe yang ditolak.
- **P1** — Perluas validasi Unicode, akurasi numerik, posisi error runtime, dan cakupan debugger. Ukur perubahan terhadap versi sebelumnya.
- **P1** — Uji ABI pada beberapa distribusi Linux dan verifikasi kegagalan yang jelas saat pustaka sistem hilang.
- **P2** — Uji Android ARM64 pada perangkat dan perluas cakupan operasi vektor. Ukur ukuran binary, kecepatan, dan memori sebelum menjanjikan dukungan.

## Riwayat migrasi awal

Tiga commit pertama sudah terbit saat aturan nomor diperkenalkan. Entri 0001–0003 merupakan indeks retrospektif dan tidak menulis ulang riwayat.

| Nomor | Commit | Hasil |
| --- | --- | --- |
| 0001 | `0ad4cb1` | Pustaka standar, argumen proses, dan operator gabungan |
| 0002 | `d8a126e` | Penanganan error dan tugas paralel |
| 0003 | `0c3dc71` | REPL, tipe, dan integrasi editor |
| 0004 | `fb449c6` | Proyek, paket, perkakas, dan HTTP lokal |
| 0005 | `116f058` | Backend ELF untuk web, TLS, WebSocket, dan database |
| 0006 | `9dcaf15` | CI dengan PostgreSQL serta MariaDB sementara |
| 0007 | `938f248` | Penghapusan pembanding C++ dan perluasan optimasi |
