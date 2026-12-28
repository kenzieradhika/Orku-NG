# Beta.1 · Compiler Orku dalam Orku

Compiler Core dalam bootstrap/compiler menghasilkan CommonJS. Seluruh tahapan penerjemahan ada di berkas .ork. Node.js menjalankan program hasil kompilasi bersama runtime/orku-runtime.cjs yang menyediakan operasi nilai, I/O dan pustaka dasar. CLI C++20 tetap menyediakan tahap awal untuk membangun dari checkout bersih, serta backend ELF dan Wasm. Seed lama terpisah dari jalur ini.

## Mencoba compiler

Jalankan dari root repo di Linux x86-64 dengan dependensi build CLI utama, Python 3 dan Node.js. Pengujian lokal menggunakan Node.js 24.24.0.

```sh
make selfhost
node tools/orku-selfhost.cjs check examples/order.ork
node tools/orku-selfhost.cjs run examples/order.ork
printf '4\n' | node tools/orku-selfhost.cjs run examples/kasir.ork
```

Perintah check memeriksa sumber dan memastikan target didukung tanpa menjalankan program. Perintah run meneruskan stdin ke program. Perintah build mencetak CommonJS ke stdout. Saat menyimpan keluaran, tempatkan orku-runtime.cjs di sebelahnya.

```sh
node tools/orku-selfhost.cjs build examples/order.ork > build/selfhost/order.cjs
node build/selfhost/order.cjs
node tools/orku-selfhost.cjs build bootstrap/compiler/compiler.ork > build/selfhost/rebuilt.cjs
cmp build/selfhost/orku.cjs build/selfhost/rebuilt.cjs
```

Antarmuka inti juga bisa digunakan tanpa adaptor CLI. Berikan satu baris nama berkas lewat stdin ke `node build/selfhost/orku.cjs`. Compiler menulis kode CommonJS saat sukses atau kode kesalahan saat gagal. Adaptor CLI mengalihkan diagnostik ke stderr.

## Verifikasi bootstrap

1. CLI utama membangun compiler.ork menjadi executable ELF tahap 0. Executable itu membaca sumber Orku compiler dan menghasilkan stage1.cjs.
2. Tes menghapus executable tahap 0. Node.js menjalankan stage1.cjs untuk menghasilkan stage2.cjs, lalu stage2.cjs untuk menghasilkan stage3.cjs. PATH kosong dan direktori sementara hanya memuat sumber Orku, runtime serta hasil bootstrap. Pengujian membandingkan ketiga keluaran byte demi byte.
3. Tes mengubah spasi pada header di salinan emit.ork dan memastikan compiler hasil perubahan berbeda. Setelah sumber dipulihkan, bootstrap berikutnya harus kembali identik.
4. Compiler generasi ketiga memeriksa 44 kasus spesifikasi dan 20 regresi. Tes menghapus sumber sebelum menjalankan program hasil kompilasi, lalu membandingkan stdout, stderr dan kode keluar dengan ekspektasi.

Tiga generasi pada pengujian lokal menghasilkan 78.247 byte per berkas dengan SHA-256 `3848f7e94683767570bbb7bcb7f65db4cf571dfb972f3394da424ed47fceb0aa`. Dari 44 kasus Core, 32 berjalan dan 12 ditolak sesuai diagnostik. Dari 20 regresi, 15 berjalan dan 5 ditolak sesuai diagnostik. Enam tes tambahan mencakup impor, contoh order, escaping, penugasan integer terbatas, salinan bertingkat dan penolakan fitur yang belum tersedia. Hash ini khusus revisi sumber yang diuji. Perubahan compiler dapat mengubah hash.

## Batas target JavaScript

Backend ini belum mencakup wait, together, modul HTTP dan database, atau json.encode dan json.decode bertipe. Pemeriksaan statis belum lengkap untuk beberapa kombinasi generik dan konstanta. Integer berukuran khusus memakai pemeriksaan saat deklarasi dan operasi dasar, tetapi propagasi tipe pada argumen fungsi dan elemen struktur belum lengkap. Penanganan try/catch belum memulihkan perubahan variabel di blok yang gagal seperti pada interpreter. Diagnostik belum menyertakan lokasi sumber. Program memiliki akses berkas sesuai izin proses Node.js. Gunakan sumber tepercaya.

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

## Pemeriksa tipe dan impor lokal

`bootstrap/compiler/check.ork` membaca input.ork beserta impor lokal, kemudian memeriksa tipe tanpa menjalankan program. Status 0 menandakan sumber diterima. Saat pemeriksaan gagal, driver mencetak kode kesalahan ke stdout dan berhenti dengan status 2.

```sh
demo=$(mktemp -d)
./orku build bootstrap/compiler/check.ork -o "$demo/checker"
cp bootstrap/compiler/*.ork "$demo/"
cp bootstrap/compiler/check.ork "$demo/input.ork"
(cd "$demo" && ./checker)
python3 tests/selfhost_types.py
```

`modules.ork` memuat definisi berdasarkan direktori berkas pengimpor, menggabungkan impor pustaka standar, dan menolak siklus atau pernyataan yang dijalankan di tingkat atas modul. Gunakan nama relatif yang berakhir dengan .ork dan pemisah /. Path absolut, komponen . atau .. serta katalog paket belum didukung.

`types.ork` memeriksa deklarasi, cakupan variabel, target penugasan, tipe primitif, list, record, enum, Option, spesialisasi fungsi, syarat cabang, kelengkapan pola enum, dan jalur pengembalian fungsi. Modul standar yang diperiksa saat ini adalah file, string, math, time dan json. Penghitungan konstanta saat pemeriksaan masih terbatas pada ekspresi integer dan boolean. Pemeriksa belum menyamai semua diagnostik C++, terutama untuk konstanta non-integer, inferensi fungsi tanpa anotasi dan pelaporan lokasi kesalahan.

Pengujian awal di Linux x86-64 membandingkan status dan kode diagnostik dengan CLI utama untuk 109 masukan, termasuk 44 kasus Core, 20 regresi dan program dengan impor bertingkat. Tes juga memeriksa bahwa file.create di sumber tidak dijalankan. Dalam tes terpisah, checker dengan PATH kosong menerima sumber checker sendiri yang terdiri dari beberapa modul. Tes ini belum membangun ulang executable.
