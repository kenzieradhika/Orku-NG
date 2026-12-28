# CLI portabel Orku

Profil `ORKU_PORTABLE` membangun compiler WebAssembly dan interpreter sebagai program C++20 untuk host 64-bit. Kode ini memakai GCC atau Clang dengan integer 128-bit dan dukungan thread. Pengujian memakai Python 3 dan Node.js. Tidak perlu memasang OpenSSL atau driver database untuk profil ini.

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

## macOS Intel dan Apple Silicon

Dari terminal native pada masing-masing Mac, siapkan Apple Clang, Python 3 dan Node.js. Jalankan dari direktori repo.

```sh
clang++ -std=c++20 -O2 -pthread -DORKU_PORTABLE src/main.cpp -o orku-portable
python3 tests/portable.py ./orku-portable
./orku-portable run examples/order.ork
```

Skrip mencetak sistem operasi dan arsitektur proses. Untuk memeriksa Apple Silicon gunakan proses arm64. Pengujian mencakup pemformatan desimal tanpa dependensi pada overload floating-point std::to_chars dari libc++.

## Android

Target Android saat ini berupa CLI terminal 64-bit dengan API minimum 28. Skrip NDK berjalan pada host Linux x86-64. Tentukan ANDROID_NDK_HOME ke direktori NDK. Skrip menghasilkan dua executable terpisah dan menampilkan arsitektur ELF masing-masing.

```sh
bash tools/build-android.sh
adb -e shell getprop ro.product.cpu.abi
python3 tests/android.py build/android/orku-x86_64
```

Perintah tes ini memerlukan satu emulator x86-64 yang sudah menyala, adb, Python 3, dan Node.js di host. Untuk emulator arm64-v8a gunakan build/android/orku-aarch64. Tes membuat direktori sementara di /data/local/tmp, mengirim program uji dan CLI, lalu memeriksa stdout, status, serta kode diagnostik dari proses Android. Modul Wasm hasil build Android disalin ke host untuk dieksekusi di Node.js. Direktori uji dihapus saat selesai. Pengujian ini tidak mencakup APK, integrasi UI, atau perangkat fisik.

## Hasil runner alpha.9.3

[GitHub Actions untuk commit 8f39686](https://github.com/kenzieradhika/Orku-NG/actions/runs/52351366403) menguji hasil perubahan parsing dan format Float. Pada Linux x86-64, perbandingan tambahan antara CLI utama dan portabel menghasilkan keluaran identik untuk 154 nilai desimal termasuk subnormal minimum dan nilai maksimum binary64.

| Platform | Hasil |
|---|---|
| [macOS Intel](https://github.com/kenzieradhika/Orku-NG/actions/runs/52351366403/job/161919597069) | Darwin x86_64, 44 Core, 20 regresi, REPL, I/O, Wasm dan desimal lulus |
| [Linux ARM64](https://github.com/kenzieradhika/Orku-NG/actions/runs/52351366403/job/161919596337) | Uji CLI portabel lulus |
| [Windows x64](https://github.com/kenzieradhika/Orku-NG/actions/runs/52351366403/job/161919596502) | Uji CLI portabel lulus |
| [Android x86-64](https://github.com/kenzieradhika/Orku-NG/actions/runs/52351366403/job/161919596185) | Emulator API 34, 44 Core dan 20 regresi lulus. Modul Wasm yang dibangun di emulator lulus pengujian di Node pada host |
| [Android ARM64](https://github.com/kenzieradhika/Orku-NG/actions/runs/52351366403/job/161919596185) | Build NDK lulus, arsitektur AArch64 terkonfirmasi dengan llvm-readelf. Belum diuji eksekusi |
| [Apple Silicon](https://github.com/kenzieradhika/Orku-NG/actions/runs/52352215740/job/161922503059) | Darwin arm64, 44 Core dan 20 regresi, REPL, I/O, Wasm dan desimal lulus pada commit b4dc853 |
