# Stabilisasi hari pertama · 29 Desember 2026 WIB

Basis `30e8991544800c016d434f75b5775a9982b07fb3`. Tidak ada perubahan sintaks, API, target, seed, atau dependensi produk.

## Pemeriksaan

Inventaris mencakup 34 modul System di Makefile, frontend pengajaran di bootstrap, editor, alat, contoh, benchmark dan tes. Penelusuran alokasi, syscall, batas tipe dan jalur kompilasi diperdalam pada compiler Core, runtime nilai, serta kedua REPL. Ini bukan verifikasi formal atas setiap jalur.

| Reproduksi | Sebelum | Sesudah |
| --- | --- | --- |
| `out 1 + 2.dua()` dengan `dua(n: Int): Int -> n * 2` | 6 | 5 |
| `out "a" + "b".twice()` dengan fungsi pengganda teks | abab | abb |
| `out not false.always()` dengan fungsi yang selalu memberi true | true | false |
| `out 2` lalu `-1 \|> out` pada baris berikutnya | ekspresi tercampur dan R306 | 2 lalu -1 |
| `u64` maksimum dibagi 3 | 0 dan sisa keliru | 6148914691236517205 dan sisa 0 |
| `out 9223372036854776s` | durasi negatif | E201 di kolom 5, status 2 |
| Tipe list bertingkat 300 lapis | melewati pemeriksaan kedalaman | berhenti di batas parser, status 2 |

## Memori

Pengukuran Linux x86-64 melalui /proc setelah pemanasan. Angka adalah perubahan ukuran virtual, RSS dan jumlah descriptor selama beban yang sama. Hasil RSS bisa berbeda sedikit antarproses.

| Beban | Sebelum | Sesudah |
| --- | --- | --- |
| REPL native, 2.048 kali `:cancel` | +131.200 KiB, +8.200 KiB, 4 → 4 | +0 KiB, +0 KiB, 4 → 4 |
| CLI portabel x64 di Linux, 4.096 kali `x = x + 1` | +524.416 KiB, +32.780 KiB, 3 → 3 | +0 KiB, +4 KiB, 3 → 3 |
| 128 pembacaan file kecil setelah menyimpan nilai pertama, batas 64 MiB | status 1 | status 0, nilai pertama utuh |
| 1.100 input pendek setelah menyimpan nilai pertama, batas 64 MiB | status 1 | status 0, nilai pertama utuh |

REPL memakai ulang blok sementara setelah perintah selesai. Definisi, input multibaris yang belum selesai dan salinan nilai aktif harus tetap hidup. Buffer baca sinkron hanya dipinjam sampai pembacaan berikutnya. String hasil disalin sesuai ukuran. Blok REPL tetap dicadangkan untuk dipakai ulang. Program biasa masih memakai arena sepanjang hidup proses sehingga loop alokasi panjang masih perlu diukur.

## Verifikasi

Jalankan dari root pada Linux x86-64 dengan dependensi tes di README.

```sh
make clean
make -j4 test test-editor test-wasm test-portable vsix
cmp build/stage1 build/stage2
python3 tests/stability.py
python3 tests/stability.py build/orku-android-x64
python3 benchmarks/native.py
```

Lokal lulus 44 kasus Core, 28 regresi compiler aktif, 102 program pustaka standar, 9 diagnostik serta tes integrasi dalam Makefile. Frontend pengajaran tetap menjalankan 44 kasus Core dan 20 regresi lamanya. Pengujian portabel x64 di Linux tidak menggantikan emulator Android. Lihat Actions pada SHA terkait untuk hasil runner dan database sementara.

Benchmark panggilan singkat hanya membandingkan build Orku. Belum ada bukti kesetaraan performa dengan Rust atau C++, jaminan keamanan memori setara Rust, atau dukungan identik seluruh platform. Editor masih memakai Node.js dan bootstrap pertama memakai seed yang diperiksa checksum.
