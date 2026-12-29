# 10 · Bootstrap dan serah terima

**Tujuan** Buktikan compiler bisa membangun ulang dirinya dan pastikan bukti berasal dari target yang benar.

## Jalur A · Native di main

[Makefile](../Makefile) membuka seed Linux x86-64, memeriksa checksum, dan merangkai source System sesuai urutan daftar modul. Seed membangun stage1, kemudian stage1 membangun stage2. Baca [catatan bootstrap](../docs/SelfHosting.md) sebelum memperbarui seed.

```sh
make clean
make test vsix
cmp build/stage1 build/stage2
PATH= ./orku bootstrap build/compiler.ork build/runtime.ork build/stage3
cmp build/stage2 build/stage3
sha256sum build/stage1 build/stage2 build/stage3
```

Dua `cmp` harus sukses tanpa keluaran. Bila ada perbedaan, bandingkan urutan modul, input runtime, versi seed dan arsitektur. [Tes selfhost](../tests/selfhost.py) juga mengubah salinan source, memastikan hasil ikut berubah, lalu memulihkan hasil asli. Ini membantu mendeteksi compiler yang hanya menyalin binary lama.

## Jalur B · Compiler portabel

Jalankan dari Linux x86-64 dengan binding Python Wasmtime untuk tes host.

```sh
python3 -m pip install wasmtime==51.0.0
make portable
make test-wasm test-portable
python3 tests/frontend.py
```

Baca [alur WASI](../docs/WebAssembly.md) dan [profil tiap platform](../docs/Portable.md). Untuk perubahan backend, pastikan compiler Wasm berhasil membangun generasi berikutnya dan byte hasilnya sama. Ubah sebuah literal pada salinan source, verifikasi bahwa hasil berubah, lalu pulihkan source. [Tes portabel](../tests/portable.py) juga membandingkan setiap image hasil kompilasi silang dengan hasil compiler Linux.

Lexer, parser dan pemeriksa tipe mandiri di [bootstrap/compiler](../bootstrap/compiler/) menerima `input.ork`. Gunakan direktori sementara untuk menguji masing-masing alat. Implementasi yang dipakai oleh perintah `orku build` berada di [selfhost](../selfhost/). Bandingkan diagnostik kedua jalur ketika mengubah aturan Core.

## Cara meneruskan PR bertumpuk

PR #11–#12 membawa Wasm, #13–#14 portabilitas, #15 lexer, #16 parser, #17 pemeriksaan tipe dan modul, lalu #18 bootstrap CommonJS. Basis awal seri ini adalah branch database lama. Periksa basis aktual setiap PR. Jangan menimpa Makefile native atau mengembalikan ketergantungan C++ di main.

1. Ambil SHA head dan base terbaru. Kelompokkan perubahan menjadi perilaku bahasa, backend, runtime, tes, dan dokumentasi.
2. Reproduksi satu fitur pada branch asal. Tulis tes hasil yang sama untuk main, kemudian port bagian yang diperlukan. Pertahankan pengujian ELF statis.
3. Periksa setiap job pada SHA yang sama. `queued` berarti menunggu. `cancelled` belum membuktikan gagal atau lulus. Baca log langkah yang gagal sebelum mengubah kode. Keberhasilan Intel tidak membuktikan Apple Silicon lulus.
4. Ikuti [aturan nomor, review dan merge](../orku.md). Gunakan nomor proyek berikutnya untuk setiap commit, PR, dan merge. Catat hasil pemeriksaan sebelum menerbitkan perubahan.

## Format serah terima saat sesi berakhir

```text
Tujuan dan batas perubahan
Branch, SHA awal, SHA terakhir yang diuji
File dan fungsi yang berubah
Perintah reproduksi serta keluaran aktual
Tes lulus, gagal, tertunda dan tautan run
Keputusan yang belum dibuat dan risiko
Langkah berikutnya yang bisa langsung dijalankan
Cara mengembalikan perubahan
```

Agen berikutnya harus bisa mengulang satu tes dari catatan ini tanpa membaca riwayat percakapan.

---

[Web dan database](09-web.md) · [Indeks](../README.md#belajar-orku)
