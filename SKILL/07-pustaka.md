# 07 · Menambah pustaka standar

**Tujuan** Pelajari cara menambahkan operasi baru tanpa mengubah grammar. Lakukan hanya di worktree latihan. `text.isBlank` di bawah adalah contoh usulan, belum menjadi API rilis.

## 1. Bekukan perilaku lama

```ork
use text
out text.trim("  ") == ""
out text.trim(" Orku ") == ""
```

Harapkan `true` lalu `false`. Tujuannya memberi nama pada pemeriksaan ini tanpa mengubah definisi whitespace. Baca `white` di [stdlib.ork](../selfhost/stdlib.ork). Implementasinya mengenali spasi ASCII dan byte 9–13.

## 2. Daftarkan tanda tangan

Di [imports.ork](../selfhost/imports.ork), cari string yang dimulai `textAPI trim:33`. Tambahkan `isBlank:23` setelah `trim:33` di dalam string yang sama. Digit pertama 2 berarti hasil Bool, digit berikutnya 3 berarti satu parameter String. `text` dan `string` menggunakan daftar yang sama. Uji kedua nama.

## 3. Implementasikan perilaku

Di `textAPI`, tepat setelah `s := val(a)` dan sebelum perhitungan panjang, tambahkan potongan System berikut.

```text
when same(m,"isBlank") {
    loop {
        when not byte(s) { give asBool(1) }
        when not white(byte(s)) { give asBool(0) }
        s = s+1
    }
}
```

Pertahankan `checkArgs` di awal fungsi. Tanpa pemeriksaan itu, nilai dinamis bisa dibaca sebagai alamat yang salah.

## 4. Uji hasil

Simpan kode berikut sebagai `build/blank.ork` setelah menjalankan `make`.

```ork
use text
out text.isBlank("")
out text.isBlank(" \t\n")
out text.isBlank("🙂")
```

```sh
./orku check build/blank.ork
./orku run build/blank.ork
./orku build build/blank.ork -o build/blank
./build/blank
```

Keluaran harus `true`, `true`, `false`. Ubah satu panggilan menjadi `text.isBlank(1)`. `check` harus menolak dengan E200. Tanpa `use text`, harapkan E101.

**Bila fitur disetujui** Tambahkan kasus sukses dan penolakan di [stdlib.py](../tests/stdlib.py) sebelum blok utama, perbarui saran editor, lalu jalankan `make test`. Jangan mengirim perubahan eksperimen bersama PR dokumentasi.

---

[Memori dan tugas paralel](06-runtime.md) · [Indeks](../README.md#belajar-orku) · [Proyek dan alat pengembang](08-proyek.md)
