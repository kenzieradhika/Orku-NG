# Membawa Orku ke platform lain

Dari checkout Linux x86-64, jalankan `make portable`. Compiler membaca source Orku System dan menulis image setiap target dengan PATH kosong. Tidak perlu memasang SDK Android, Visual Studio, compiler C++, Node.js atau linker untuk menghasilkan file tersebut. Seed awal tetap berupa executable Linux yang checksum-nya tercatat di Makefile.

| Target | CLI dari `make portable` | Bentuk hasil |
| --- | --- | --- |
| Linux x86-64 | `orku` di root | ELF64 statis untuk Core dasar |
| Linux ARM64 dan Android ARM64 | `build/orku-arm64` | ELF64 AArch64 |
| Android x86-64 | `build/orku-android-x64` | ELF64 untuk terminal |
| Windows x64 | `build/orku.exe` | PE32+ console dengan Kernel32 |
| macOS Intel | `build/orku-macos-x64` | Mach-O x86-64 |
| macOS Apple Silicon | `build/orku-macos-arm64` | Mach-O arm64 |
| WASI Preview 1 | `build/orku.wasm` | [WebAssembly](WebAssembly.md) |

## Menjalankan CLI

Salin CLI sesuai platform. File yang diunduh dari artefak GitHub perlu izin eksekusi di Unix. Di macOS, tandatangani lokal file yang kamu bangun dan percaya dengan `codesign --force --sign - ./orku-macos-arm64`. Lakukan juga untuk program Mach-O yang dihasilkan. Ganti nama sesuai arsitektur.

Contoh di Linux ARM64 dari root checkout dengan artefak hasil cross-build.

```sh
chmod +x build/orku-arm64
build/orku-arm64 check examples/order.ork
build/orku-arm64 run examples/order.ork
build/orku-arm64 build --target arm64 examples/order.ork -o build/order-arm
./build/order-arm
```

Di Windows, jalankan dari PowerShell.

```powershell
.\build\orku.exe run examples\order.ork
.\build\orku.exe build --target windows-x64 examples\order.ork -o order.exe
.\order.exe
```

Di Android, gunakan direktori uji baru pada emulator yang kamu miliki, misalnya melalui adb. Pilih binary sesuai ABI. Ini CLI untuk terminal. Pembuatan APK belum tersedia.

```sh
adb shell mkdir /data/local/tmp/orku-demo
adb push build/orku-android-x64 /data/local/tmp/orku-demo/orku
adb push examples/order.ork /data/local/tmp/orku-demo/
adb shell 'cd /data/local/tmp/orku-demo && chmod 700 orku && ./orku run order.ork'
```

## Cara kerja dan batas

- `check`, `run`, `repl`, `build --target` dan `bootstrap` tersedia di profil portabel. Tentukan target eksplisit untuk build aplikasi. Pilih nama output baru. CLI portabel menerima file lama yang identik dan menolak menimpa isi berbeda. Jika penulisan terputus, periksa file parsial sebelum mengulang.
- `run` portabel menjalankan instruksi internal dengan VM Orku di [portable.ork](../selfhost/portable.ork). `build` menulis kode mesin atau modul Wasm secara langsung. VM hanya menerima instruksi hasil kompilasi dalam proses. Stack VM berukuran 8 MiB. Sesi REPL portabel berhenti saat error fatal. Gunakan CLI Linux x86-64 untuk isolasi per perintah.
- Gunakan Core dengan aritmetika, fungsi, list, record, enum, Option, impor lokal, input, teks, JSON dan `file.read`. Profil native portabel juga mendukung `file.create` dan `file.exists`. Gunakan Linux x86-64 untuk profil System pengguna, jaringan, database, waktu, angka acak, tugas paralel, exception dan manajemen paket. Tidak semua bentuk jalur alias atau symlink dideteksi sebagai modul yang sama.
- Perintah bootstrap memperlakukan compiler dan runtime sebagai source System tepercaya. Jangan menjalankan binary dari source yang tidak dikenal. Executable Windows memakai alamat tetap dan belum mendukung ASLR. Target macOS memakai ABI syscall Darwin dan memerlukan verifikasi pada versi OS tujuan.
- [CI portabel](../.github/workflows/portable.yml) menguji hasil di Linux ARM64, Windows, macOS dan emulator Android x86-64. Dukungan Android ARM64 memerlukan pengujian perangkat terpisah. Periksa job pada SHA yang akan digunakan. Keberhasilan cross-build saja hanya memverifikasi pembentukan file.

## Asal migrasi

PR #11–12 menentukan perilaku Wasm. PR #13–14 menetapkan kontrak CLI lintas platform. Lexer, parser, pemeriksa tipe dan pemuat modul #15–17 berada di [bootstrap/compiler](../bootstrap/compiler/). Jalankan `python3 tests/frontend.py` untuk mengecek alat pembelajaran ini. Ketiganya membaca `input.ork` dari direktori kerja.

PR #18 membuktikan compiler dapat membangun ulang dirinya. Implementasi saat ini memakai [bootstrap native](SelfHosting.md) dan bootstrap Wasm. Source historis di [3ebb400](https://github.com/kenzieradhika/Orku-NG/tree/3ebb400eea0637e8c096bd16090f93a20fe88f8d) menghasilkan CommonJS. Opsi keluaran itu tidak disertakan agar compiler dan runtime berfungsi tanpa JavaScript.
