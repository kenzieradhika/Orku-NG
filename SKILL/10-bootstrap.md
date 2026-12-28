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

## Jalur B · Eksperimen Beta.1 di PR #18

Pada [revisi 3ebb400](https://github.com/kenzieradhika/Orku-NG/tree/3ebb400eea0637e8c096bd16090f93a20fe88f8d), `bootstrap/compiler` berisi lexer, parser, pemeriksa tipe, pemuat modul dan emitter CommonJS. Tahap awal memakai CLI C++20. Hasil CommonJS memakai runtime Node.js. Jalankan percobaan ini dalam worktree terpisah setelah meninjau source dan dependensinya.

```sh
git fetch origin refs/pull/18/head
git worktree add --detach ../orku-beta 3ebb400eea0637e8c096bd16090f93a20fe88f8d
cd ../orku-beta
make selfhost
node tools/orku-selfhost.cjs run examples/order.ork
node tools/orku-selfhost.cjs build bootstrap/compiler/compiler.ork > build/selfhost/rebuilt.cjs
cmp build/selfhost/orku.cjs build/selfhost/rebuilt.cjs
```

[Run 52355602478](https://github.com/kenzieradhika/Orku-NG/actions/runs/52355602478) mencatat tiga hasil 78.247 byte pada revisi itu. Jangan memakai ukuran tersebut sebagai syarat build setelah source berubah. Kembali ke worktree native sebelum meneruskan implementasi.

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
