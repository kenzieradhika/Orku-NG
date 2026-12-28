# 08 · Proyek dan alat pengembang

**Tujuan** Pahami perbedaan impor relatif, paket bernama, dan kode yang belum disimpan editor.

## Pecah satu program menjadi dua file

Buat direktori baru dengan `./orku new build/toko`. Simpan fungsi berikut di `build/toko/harga.ork`.

```ork
subtotal(harga: Int, jumlah: Int): Int -> harga * jumlah
```

Ganti isi `build/toko/main.ork` dengan program berikut.

```ork
use "harga.ork"
out subtotal(5000, 4)
```

```sh
./orku check build/toko/main.ork
./orku run build/toko/main.ork
./orku fmt --check build/toko/main.ork
```

Harapkan `20000`. Impor relatif dicari dari file pengimpor. Tambahkan sementara `use "main.ork"` di atas fungsi harga untuk memicu E105. Hapus baris itu. Jangan menyisipkan perintah tingkat atas ke modul yang diimpor. [project.ork](../selfhost/project.ork) membedakan file aktif dan file yang telah selesai diproses.

## Ubah menjadi paket

```sh
cli="$PWD/orku"
(
    cd build/toko
    "$cli" add harga.ork
    "$cli" install
    printf 'use harga\nout subtotal(5000, 4)\n' > main.ork
    "$cli" run
)
```

Sekarang `use harga` membaca snapshot dari `orku.lock`. Ubah fungsi harga dan jalankan kembali. Hasil lama tetap berlaku hingga `install` memperbarui snapshot. Jika hasil berbeda, telusuri `lockedModule` di [packages.ork](../selfhost/packages.ork).

## Editor dan sesi interaktif

- `fmt file.ork` mencetak hasil. `fmt --write file.ork` memperbarui file. Hindari `fmt` tanpa argumen jika hanya ingin meninjau.
- `check --stdin path.ork` memungkinkan editor mengirim teks dari buffer. Impor tetap dibaca dari disk.
- Di REPL, masukkan `x := 7`, `x = 1 / 0`, lalu `x`. Nilai terakhir tetap 7. Periksa `sessionBegin` dan `sessionEnd` di [repl.ork](../selfhost/repl.ork) bila sesi rusak.

**Verifikasi** Jalankan `python3 tests/projects.py`, `python3 tests/devtools.py`, `python3 tests/lsp.py`, `node tests/editor.js` dan `make vsix`. Pastikan editor menggunakan CLI dari checkout yang sedang diuji.

---

[Menambah pustaka standar](07-pustaka.md) · [Indeks](../README.md#belajar-orku) · [Web dan database](09-web.md)
