# Toolkit Orku 0.1.0-alpha.9-dev

Kolom build di bawah merujuk ke ELF Linux x86-64. Cakupan [target WebAssembly](WebAssembly.md) dicatat terpisah.

Ekstensi eksperimental ini melengkapi draf Core. Gunakan Linux x86-64. Jalankan `make test` untuk menguji CLI, interpreter, native, dan bootstrap. Perintah `make test-editor` memerlukan Node.js.

| Fitur | check dan run | build dan ir |
|---|---|---|
| Pustaka dasar, modul lokal dan paket | Ya | Ya |
| try, catch, raise, together | Ya | Ya |
| http, web, sqlite, postgres, mysql, json.encode, json.decode | Ya | E020 |

## Pustaka dasar

Impor setiap modul dengan `use nama`. Coba `./orku run examples/project/main.ork` dan `./orku build examples/project/main.ork -o build/kasir-json`.

| Operasi | Kontrak |
|---|---|
| `string.at(s, i)` | String satu karakter Unicode, indeks dari nol. R303 jika di luar batas |
| `string.trim(s)` | Buang spasi, tab, CR dan LF pada kedua ujung |
| `string.upper(s)`, `string.lower(s)` | Ubah kapitalisasi ASCII, pertahankan karakter lain |
| `string.contains(s, bagian)` | Bool, peka huruf besar dan kecil |
| `math.sign(n)` | Int bernilai -1, 0 atau 1 |
| `time.now()` | Int, milidetik sejak epoch Unix menurut jam sistem |
| `file.exists(path)` | Bool, jalur ada menurut pemeriksaan akses OS |
| `file.create(path, teks)` | Bool, membuat berkas baru dengan izin maksimum 0600. Menolak jalur yang sudah ada. Kegagalan I/O dapat menyisakan berkas parsial |
| `json.valid(teks)` | Bool, validasi sintaks satu nilai JSON hingga kedalaman 128 |
| `json.quote(teks)` | Ubah satu String menjadi literal string JSON lengkap dengan tanda kutip |

Gunakan kurawal ganda untuk menulis kurawal harfiah di string Orku. JSON belum memiliki pemetaan otomatis ke record.

## Modul dan paket lokal

`use "harga.ork"` membaca modul relatif terhadap berkas pengimpor. Modul hanya boleh berisi impor, fungsi, dan tipe. Semua definisi masuk ruang nama program yang sama. Pemuatan berulang melalui beberapa modul digabung, siklus dan nama duplikat ditolak. Batas rantai impor 64 berkas. Posisi diagnostik dari modul dapat masih mencantumkan nama berkas utama. REPL hanya menerima impor bawaan.

Contoh membuat proyek baru dari root repo dengan Bash

```sh
export PATH="$PWD:$PATH"
mkdir demo
cd demo
orku init
orku add ../examples/project/harga.ork
orku install
printf 'use harga\nout subtotal(5000, 4)\n' > main.ork
orku run main.ork
orku build main.ork
./main
```

`init` membuat `orku.toml`. `add` mendaftarkan jalur relatif terhadap direktori proyek atau jalur absolut. Nama paket mengikuti nama berkas tanpa ekstensi. Manifest mendukung bagian `[dependencies]` dengan satu pasangan `nama = "jalur.ork"` per baris. Gunakan perintah CLI untuk menulisnya.

`install` mengambil ulang isi sumber lokal dan menyimpan salinan persis dalam `orku.lock` di direktori proyek. Simpan berkas utama di sebelah lock. Paket boleh memakai impor bernama yang juga didaftarkan. Impor berbasis jalur di dalam paket belum didukung. Lihat [katalog lokal berversi](DeveloperTools.md#katalog-paket-berversi) untuk memilih versi dari direktori. Periksa izin distribusi sebelum membagikan lock karena berisi kode sumber. Gunakan proyek dan sumber tepercaya.

## Penanganan error dan tugas

```ork
proses(n: Int) -> {
    when n < 0 {
        raise "Angka negatif"
    }
    out n
}

try {
    together {
        proses(1)
        proses(-2)
    }
} catch pesan {
    out pesan
}
```

`try { ... } catch nama { ... }` menangkap error runtime berkode R. Variabel penangkap bertipe String dan hanya dapat dibaca. `raise ekspresiString` menghasilkan R308. Perubahan nilai lokal dalam blok yang gagal dibatalkan. I/O yang telah berlangsung tetap terjadi. Error statis dan `stop` tidak ditangkap. Di REPL, tulis `} catch nama {` pada satu baris.

`together` menerima 1–16 pernyataan panggilan. Setiap tugas memiliki salinan nilai sendiri dan hasil panggilan diabaikan. Tugas dapat selesai dalam urutan apa pun. Blok menunggu semuanya lalu meneruskan kegagalan pertama menurut urutan sumber. Tidak ada pembatalan otomatis. Tugas bertingkat dan input `ask` di dalam tugas menghasilkan R309. Sinkronkan sendiri akses ke sumber daya eksternal.

### Perilaku executable Linux x86-64

Pada awal `try`, runtime menyimpan slot fungsi aktif dan menambah referensi nilai yang dibagi. Jika terjadi error runtime, runtime melepas frame pemanggilan yang dilewati, memulihkan slot, dan menjalankan `catch`. Ketika blok selesai normal, `give`, `break`, dan `next` yang keluar dari blok melepaskan salinan pemulihan. Dampak eksternal seperti penulisan file tetap terlihat. Biaya setiap blok aktif sebanding dengan jumlah slot fungsi tersebut.

Interpreter memakai thread. ELF memakai satu proses Linux per tugas melalui `fork`. Proses induk menunggu semua anak dengan `wait4`, kemudian meneruskan error atau status `stop` pertama menurut urutan kode sumber. Setiap tugas memakai satu deskriptor `memfd_create` untuk mengirim pesan error tanpa bergantung pada kapasitas pipe. Jika proses atau deskriptor tidak dapat dibuat, tugas itu gagal dengan R309. Lingkungan harus mengizinkan syscall tersebut. Blok tidak menyediakan pembatalan atau batas waktu otomatis. Urutan cetak antartugas dapat berubah, dan keluaran yang panjang dapat bercampur.

Jalankan `python3 tests/runtime.py` untuk membandingkan hasil interpreter dan ELF. Tes mencakup error bertingkat, pemulihan list, pola lompatan keluar blok, dua tugas yang harus saling menunggu, serta pesan error besar dan karakter NUL.

## HTTP lokal

Lihat [panduan web dan SQLite](Web.md) untuk server dengan banyak rute, middleware, template dan API menu.

Jalankan `./orku run examples/http.ork` lalu segera jalankan `./orku run examples/client.ork` di terminal kedua. Hasilnya `Halo dari Orku!`.

- `http.serve(port, teks)` menunggu satu GET pada 127.0.0.1, mengirim teks UTF-8 untuk semua jalur, menutup koneksi dan mengembalikan Bool.
- `body := http.get(port, "/") else { stop 1 }` menerima respons HTTP 200 berisi teks UTF-8. Jalur dimulai dengan garis miring. Koneksi ditutup setelah respons.
- Port 1–65535, isi maksimum 1 MiB, header maksimum 8 KiB, batas tunggu 5 detik per soket. Hanya untuk percobaan lokal. TLS, transfer chunked, routing dan koneksi persisten belum didukung.

## Ekstensi VS Code

Jalankan `make vsix` lalu `code --install-extension build/orku-ng.vsix` atau pilih **Extensions → Install from VSIX**. Buka berkas `.ork`. Ketik `string.` untuk melihat fungsi dan parameter. Ekstensi menyediakan grammar TextMate dan saran berbasis teks untuk nama lokal serta pustaka. Ekstensi juga memakai CLI untuk diagnostik dan format. Lihat [panduan LSP](DeveloperTools.md#ekstensi-vs-code-dan-language-server-protocol) untuk penggunaan server terpisah.

## Bootstrap Seed

`bootstrap/seed.ork` adalah penerjemah yang ditulis dalam Orku. Ia membaca `input.ork` dari direktori kerja, lalu mencetak C++20 yang menggunakan `bootstrap/seed.hpp`. Jalankan `python3 tests/bootstrap.py` untuk membangun tiga generasi di direktori sementara.

1. Compiler utama menghasilkan stage 0 berupa ELF native dari Seed.
2. Stage 0 menerjemahkan Seed ke C++20. g++ membangun stage 1.
3. Stage 1 menerjemahkan Seed kembali. g++ membangun stage 2. Tes membandingkan ketiga keluaran C++ byte demi byte dan menjalankan program pembanding.

Subset Seed mendukung satu pernyataan per baris, variabel lokal, ekspresi dasar, string tanpa interpolasi, `when`, `loop`, `next`, `break`, `stop`, `out`, `file.read`, `len`, `string.at` dan `string.contains`. Gunakan hanya input tepercaya dalam subset ini. Seed tidak melakukan pemeriksaan tipe lengkap, tidak menerapkan seluruh semantik overflow Orku, dan menghasilkan kode untuk toolchain C++. Compiler utama beserta backend ELF masih C++.

## Penggabungan list

Operator `+` menggabungkan dua list dengan tipe elemen yang sama di interpreter, ELF dan WebAssembly. Hasilnya memiliki semantik nilai. Mengubah elemen hasil, termasuk elemen bertingkat, tidak mengubah sumber. Contoh ini mencetak 1 lalu 9.

```orku
asal := [[1], [2]]
gabungan := asal + asal
gabungan[0][0] = 9
out asal[0][0]
out gabungan[0][0]
```

`[1] + [true]` menghasilkan E200. Beri anotasi bila tipe list kosong di sebelah kiri tidak dapat disimpulkan.
