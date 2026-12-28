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

## Parser dalam Orku

`parseSource(input)` di bootstrap/compiler/parser.ork menghasilkan list Ast dalam urutan preorder. Untuk setiap node, op menyatakan operasi, text adalah ejaan token, annotation memuat informasi tipe dan generic memuat nama parameter tipe. width menghitung node itu sendiri dan seluruh turunannya. Anak pertama ada di indeks berikutnya. Tambahkan width ke indeks suatu anak untuk berpindah ke saudara berikutnya.

```sh
demo=$(mktemp -d)
./orku build bootstrap/compiler/parse.ork -o "$demo/parse"
cp examples/order.ork "$demo/input.ork"
(cd "$demo" && ./parse)
```

Driver parse.ork mencetak lima baris per node dalam urutan field di atas. Empat string pertama dikutip sebagai JSON, diikuti bilangan bulat. Driver membaca satu unit sumber tanpa memuat isi impor.

Pada pengujian awal, tokens.ork dan parse.ork cocok dengan frontend C++ untuk 121 sumber termasuk parser dan lexer sendiri. tests/selfhost_lexer.py membandingkan setiap field hasil traversal serta kode kesalahan dan status untuk sumber yang ditolak. Pengujian ini memeriksa sintaks. Program dengan kesalahan tipe masih bisa menghasilkan pohon yang valid.

Pembuatan daftar token dengan penggabungan berulang menyalin banyak elemen pada masukan besar. Untuk saat ini jalankan parser dengan backend ELF. Beban memori dan waktu mode interpreter untuk parsing diri sendiri belum diuji.

## Kriteria selesai

Compiler C++20 masih membangun lexer dan parser. Tahap berikutnya meliputi pemeriksaan tipe dan pembangkitan kode dalam Orku. Untuk menyatakan Beta.1, compiler hasil bootstrap harus mampu membangun ulang compiler yang sama secara konsisten tanpa memanggil frontend C++ Orku. Hasilnya juga harus diuji terhadap program Core yang valid dan program yang harus ditolak. Membaca struktur sumber sendiri atau mengulang tes Seed saja belum memenuhi kriteria tersebut.
