![Orku — Bahasa pemrograman native dari Indonesia](assets/orku-banner.gif)

# Orku NG

**0.1.0-alpha.11-native** · Linux x86-64 dan [target portabel](docs/Portable.md) · Ekstensi `.ork`

Orku adalah bahasa pemrograman yang bisa dipakai dari satu file kecil sampai aplikasi dengan beberapa modul. Compiler dan runtime ditulis dalam Orku. Perintah `orku build` menghasilkan executable ELF langsung dari source, tanpa PHP, C++, assembler, atau linker eksternal.

[Mulai](#mulai) · [Contoh program](#contoh-program) · [Perintah](#perintah) · [Panduan kontributor dan agen AI](orku.md) · [Spesifikasi awal](docs/Orku-v0.1.md) · [Logo](assets/orku.svg)

## Belajar Orku

[Sepuluh pelajaran untuk pengembang dan agen AI](SKILL/) mengikuti satu alur dari program pertama sampai verifikasi compiler. Mulai dari bab 01. Jika melanjutkan PR portabel atau Beta.1, baca juga bab 10.

- [01 · Mulai dari checkout bersih](SKILL/01-mulai.md)
- [02 · Menulis program Core](SKILL/02-core.md)
- [03 · Tipe dan data](SKILL/03-tipe.md)
- [04 · Membaca compiler](SKILL/04-compiler.md)
- [05 · IR dan executable ELF](SKILL/05-elf.md)
- [06 · Memori dan tugas paralel](SKILL/06-runtime.md)
- [07 · Menambah pustaka standar](SKILL/07-pustaka.md)
- [08 · Proyek dan alat pengembang](SKILL/08-proyek.md)
- [09 · Web dan database](SKILL/09-web.md)
- [10 · Bootstrap dan serah terima](SKILL/10-bootstrap.md)

## Mulai

Gunakan Linux x86-64 dengan GNU Make, coreutils, dan gzip. Jalankan dari terminal biasa tanpa hak root.

```sh
git clone https://github.com/kenzieradhika/Orku-NG.git
cd Orku-NG
make
export PATH="$PWD:$PATH"
orku --version
orku run examples/hello.ork
```

`make` memeriksa checksum seed, lalu membangun compiler dua kali dengan PATH kosong. Proses berhenti jika byte kedua hasil berbeda. [Cara bootstrap dan batas kepercayaan seed](docs/SelfHosting.md) menjelaskan langkahnya.

## WebAssembly dan platform lain

Dari Linux x86-64 kamu bisa membangun program untuk platform lain tanpa C++ atau Node.js. Pilih satu perintah sesuai target.

```sh
./orku build --target wasm examples/wasm.ork -o build/squares.wasm
./orku build --target arm64 examples/order.ork -o build/order-arm
./orku build --target windows-x64 examples/order.ork -o build/order.exe
./orku build --target macos-x64 examples/order.ork -o build/order-intel
./orku build --target macos-arm64 examples/order.ork -o build/order-apple
./orku build --target android-x64 examples/order.ork -o build/order-android
```

Jalankan `make portable` untuk membuat CLI setiap target. Ikuti [petunjuk platform](docs/Portable.md) untuk pemilihan arsitektur, izin eksekusi dan tanda tangan lokal macOS. [Modul WebAssembly](docs/WebAssembly.md) memerlukan mesin WASI Preview 1. Contoh kuadrat mencetak `Total 55` pada baris terakhir.

## Contoh program

Simpan sebagai `main.ork`.

```ork
harga :: 5000
jumlah := 4
total := harga * jumlah

check total {
    >= 20000 => out "Gratis ongkir"
    _ => out "Tarif biasa"
}
out "Total Rp{total}"
```

`::` membuat konstanta. `:=` membuat variabel. `check` memilih cabang yang cocok dan `_` menangani kasus lainnya.

```sh
orku check main.ork
orku run main.ork
orku build main.ork
./main
```

Kedua cara menjalankan program menghasilkan keluaran yang sama.

```text
Gratis ongkir
Total Rp20000
```

Untuk belajar lewat terminal, jalankan `orku repl`, ketik `x := 5`, lalu `x + 3`. Gunakan `:vars` untuk melihat nilai, `:cancel` untuk membatalkan blok, `:reset` untuk memulai ulang, dan `:quit` untuk keluar.

## Perintah

| Tujuan | Contoh |
| --- | --- |
| Membuat proyek | `orku new toko`, lalu `cd toko` |
| Menyiapkan direktori yang sudah ada | `orku init` |
| Memeriksa proyek tanpa menjalankannya | `orku check` |
| Menentukan nama executable | `orku build main.ork -o toko` |
| Membaca jejak operasi compiler | `orku ir main.ork` |
| Menampilkan format atau menyimpan perubahan | `orku fmt main.ork` atau `orku fmt --write main.ork` |
| Memeriksa format dan peringatan | `orku fmt --check main.ork` lalu `orku lint main.ork` |
| Membaca deklarasi dan komentar dokumentasi | `orku doc main.ork` |
| Melangkah di debugger | `orku debug main.ork`, lalu `b 4`, `c`, `p total`, `q` |
| Mengukur waktu kompilasi dan eksekusi | `orku bench main.ork --runs 5` |
| Menjalankan file berakhiran `_test.ork` | `orku test` |
| Memeriksa lingkungan dan bantuan | `orku doctor`, `orku --help` |

Saat nama file dihilangkan, CLI membaca `entry` dari `orku.toml` atau memakai `main.ork`. **`orku fmt` tanpa nama file menulis ulang file utama proyek.** Gunakan `--check` untuk pemeriksaan tanpa perubahan.

## Jelajahi fitur

| Program | Yang bisa dipelajari |
| --- | --- |
| [Kasir](examples/kasir.ork) | Input, konversi angka, pipeline, dan penanganan kegagalan |
| [Pesanan](examples/order.ork) | Struct, enum, fungsi generik, dan Option |
| [Modul harga](examples/project/main.ork) | Impor relatif dan operasi string |
| [Tugas paralel](examples/tasks.ork) | `together`, `wait`, `try`, `raise`, dan `catch` |
| [Penghitung baris](tools/source_stats.ork) | Membaca file dan mengolah teks |
| [Server](examples/http.ork) dan [klien](examples/client.ork) | HTTP lokal satu permintaan, jalankan di dua terminal |
| [API menu](examples/menu_api.ork) | Routing, JSON, migrasi dan CRUD SQLite |
| [Relasi](examples/relations.ork) | Relasi satu dan banyak data di SQLite |
| [API aman](examples/secure_api.ork) | HTTPS, Bearer, dan WebSocket dengan sertifikat sendiri |
| [PostgreSQL](examples/postgres.ork) dan [MySQL](examples/mysql.ork) | Query berparameter lewat profil lingkungan |

Pustaka standar meliputi `text` dan `string`, `list`, `math`, `time`, `random`, `file`, `path`, `os`, `hex`, `base64`, `url`, `json`, dan `http`. Lihat [daftar operasi](selfhost/imports.ork) dan [102 contoh regresi](tests/stdlib.py). Gunakan `random` untuk simulasi saja.

### Paket lokal

```sh
mkdir katalog
orku pack examples/project/harga.ork 1.0.0 --registry katalog
orku list --registry katalog
orku new demo
cd demo
orku add harga@1.0.0 --registry ../katalog
orku install
printf 'use harga\nout subtotal(5000, 4)\n' > main.ork
orku run
```

`install` menyimpan salinan source paket di `orku.lock`. Jalankan dari direktori proyek dan simpan manifest serta lockfile bersama source.

## Kapan executable membutuhkan pustaka lain?

Program Core biasa, CLI, dan HTTP sederhana menghasilkan ELF statis. Program yang mengimpor modul berikut menggunakan loader Linux x86-64 dan glibc dengan dukungan `dlopen` dan `dlsym`.

| Modul | Pustaka saat dijalankan |
| --- | --- |
| `sqlite` | `libsqlite3.so.0` |
| `web` | HTTPS memakai `libssl.so.3`. Bearer dan WebSocket memakai `libcrypto.so.3` |
| `postgres` | `libpq.so.5` |
| `mysql` | `libmariadb.so.3` |

Server mendengarkan di loopback. Untuk API menu, jalankan `orku run examples/menu_api.ork` di direktori yang boleh membuat `menu.db`, lalu coba `curl http://127.0.0.1:8080/menu`. Contoh HTTPS memerlukan `cert.pem`, `key.pem`, dan variabel `ORKU_API_TOKEN` berisi token acak 32–1024 karakter. Jangan masukkan rahasia ke Git.

Untuk database lokal, gunakan awalan `ORKU_PG` atau `ORKU_MY` dengan akhiran `_DATABASE`, `_USER`, `_PASSWORD`, dan `_PORT`. Gunakan database sementara untuk tes.

## Pengujian dan editor

```sh
make clean
make test
make test-wasm test-portable
make test-editor vsix
make test-live-db
```

Tes utama memakai Python 3, readelf, OpenSSL 3 dan pustaka tabel di atas. Untuk tes Wasm dan portabel, pasang `python3 -m pip install wasmtime==51.0.0`. Hanya tes editor dan server bahasa VS Code yang memerlukan Node.js 18+. Perintah terakhir memerlukan dua server database yang sudah disiapkan. [CI](.github/workflows/native.yml) menyediakannya dalam container sementara. Pasang `build/orku-ng.vsix` lewat **Install from VSIX** di VS Code. Untuk klien LSP lain, jalankan `node editors/vscode/lsp.js`. Pastikan `orku` ada di PATH atau atur `ORKU_BIN` ke path absolut.

## Batas versi alpha

Fitur web, database, tugas paralel dan profil System pengguna masih terbatas pada Linux x86-64. Compiler belum menjamin keamanan memori atau performa setara Rust. Sebagian pemeriksaan tipe masih terjadi saat program berjalan. Arena Core dapat bertambah selama proses panjang. Profil System mengizinkan akses alamat dan syscall secara langsung. Jalankan hanya kode tepercaya.

[Daftar pekerjaan berikutnya dan aturan perubahan](orku.md) · [Detail compiler](docs/SelfHosting.md)
