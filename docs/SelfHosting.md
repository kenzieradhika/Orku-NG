# Jalur menuju Beta.1

Compiler utama dibangun dari C++20. Seed lama menerjemahkan subset kecil dan memakai seed.hpp. Pekerjaan compiler Core dalam Orku ditempatkan terpisah di bootstrap/compiler.

## Lexer dalam Orku

`lexer.ork` membaca token dari teks UTF-8, memeriksa operator dan akhiran angka, memproses komentar serta melacak tanda kurung dan baris lanjutan. `tokens.ork` membaca input.ork dari direktori kerja dan mencetak satu token yang dikutip sebagai string JSON per baris. Driver menambahkan ruang kosong untuk lookahead. Ukuran sumber asli menentukan akhir aliran. Kesalahan leksikal mencetak kode E001 atau E020 dan menghasilkan status 2.

Contoh dari direktori utama repo setelah make pada Linux x86-64 memakai direktori sementara agar tidak menimpa kode pengguna.

```sh
demo=$(mktemp -d)
./orku build bootstrap/compiler/tokens.ork -o "$demo/tokens"
cp examples/order.ork "$demo/input.ork"
(cd "$demo" && ./tokens)
python3 tests/selfhost_lexer.py
```

Pengujian membandingkan urutan token dengan lexer produksi di src/parser.hpp. Untuk sumber yang ditolak, tes membandingkan kode akhir dan status keluar. Corpus mencakup 44 kasus spesifikasi, 20 regresi, contoh program, Seed, kedua sumber lexer sendiri, karakter Unicode, komentar, angka, CRLF, dan escape salah. Pemindai belum menghasilkan lokasi baris dan kolom. Pemakaian string.at berulang masih mahal untuk berkas besar.

## Kriteria selesai

Lexer ini masih dibangun oleh compiler C++20. Tahap berikutnya meliputi parser, pemeriksaan tipe dan pembangkitan kode yang diimplementasikan dalam Orku. Untuk menyatakan Beta.1, compiler hasil bootstrap harus mampu membangun ulang compiler yang sama secara konsisten tanpa memanggil frontend C++ Orku. Hasilnya juga harus diuji terhadap program Core yang valid dan program yang harus ditolak. Membaca token sumber sendiri atau mengulang tes Seed saja belum memenuhi kriteria tersebut.
