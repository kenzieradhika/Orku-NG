# CLI portabel Orku

Profil `ORKU_PORTABLE` membangun compiler WebAssembly dan interpreter sebagai program C++20 untuk host 64-bit. Kode ini memakai GCC dengan integer 128-bit dan dukungan thread. Pengujian memakai Python 3 dan Node.js. Tidak perlu memasang OpenSSL atau driver database untuk profil ini.

## Linux ARM64

Jalankan di host Linux ARM64 dengan g++ dan make.

```sh
make test-portable
./build/orku-portable run examples/order.ork
./build/orku-portable build --target wasm examples/order.ork -o build/order.wasm
node tools/run-wasm.mjs build/order.wasm
```

## Windows x64

Gunakan PowerShell dengan g++ MinGW-w64 UCRT64 yang mendukung thread POSIX. Jalankan dari direktori repo.

```powershell
g++ -std=c++20 -O2 -Wall -Wextra -pthread -static -DORKU_PORTABLE src/main.cpp -o orku-portable.exe
python tests/portable.py .\orku-portable.exe
.\orku-portable.exe run examples/order.ork
.\orku-portable.exe build --target wasm examples/order.ork -o order.wasm
node tools/run-wasm.mjs order.wasm
```

Nilai IR memakai integer 64-bit eksplisit agar u64 dan bit Float tidak terpotong pada Windows. Stream standar Windows memakai mode biner untuk mempertahankan byte UTF-8 dan akhir baris. Gunakan nama berkas ASCII untuk pengujian Windows sampai jalur Unicode diuji.

## Cakupan dan verifikasi

CLI menyediakan check, run, repl, ir, build --target wasm, formatter, lint, dokumentasi, debugger dan pengelola paket lokal. Kompilasi langsung ke executable dari sumber Orku tetap khusus backend Linux x86-64. Profil portabel menolak build tanpa target Wasm dan modul HTTP, web, SQLite, MySQL serta PostgreSQL dengan E022. Perintah test dan bench yang bergantung pada proses anak Linux tidak dimasukkan.

Pada Linux x86-64, `make test-portable` memeriksa 44 program spesifikasi dan 20 regresi masing-masing dalam mode check dan run. Tes juga menjalankan REPL, pembuatan berkas tanpa menimpa, penolakan modul tertentu, pencetakan u64 maksimum, Float, Unicode, dan dua kali build serta eksekusi Wasm dengan Node.

## Hasil runner alpha.9.2

[GitHub Actions untuk commit 38c9ca9](https://github.com/kenzieradhika/Orku-NG/actions/runs/52350131792) membangun dan menjalankan CLI secara terpisah di kedua host. Job memeriksa arsitektur runner sebelum kompilasi.

| Host terdeteksi | check dan run | Pengujian tambahan |
|---|---|---|
| [Linux aarch64](https://github.com/kenzieradhika/Orku-NG/actions/runs/52350131792/job/161915366829) | 44 Core dan 20 regresi lulus | REPL, I/O biner, penolakan modul, nilai 64-bit dan Wasm lulus |
| [Windows AMD64](https://github.com/kenzieradhika/Orku-NG/actions/runs/52350131792/job/161915367491) | 44 Core dan 20 regresi lulus | REPL, I/O biner, penolakan modul, nilai 64-bit dan Wasm lulus |

Hasil berlaku untuk profil portabel dan commit tersebut. Menjalankan aplikasi hasil kompilasi native langsung untuk ARM64 atau PE masih di luar cakupan profil ini.
