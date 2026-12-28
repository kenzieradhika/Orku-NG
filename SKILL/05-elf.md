# 05 · IR dan executable ELF

**Tujuan** Buktikan optimasi mempertahankan hasil dan error. Simpan program berikut sebagai `build/fold.ork`.

```ork
when false { out 1 / 0 }
out 2 + 3 * 4
```

```sh
./orku ir build/fold.ork
./orku build build/fold.ork -o build/fold
env PATH= ./build/fold
readelf -lW build/fold
```

Cari `imm=14` dan satu operasi `Print`. Program mencetak `14`. Pada versi ini IR berupa jejak penurunan operasi. `foldTree` menelusuri ekspresi integer kecil, sedangkan `foldScalar` menangani beberapa literal lain. Jika percobaan pelipatan gagal, cursor harus kembali ke posisi semula agar compiler tetap menghasilkan operasi biasa.

## Jangan hilangkan kegagalan

```ork
out 1 / 0
```

Simpan sebagai `build/trap.ork`. Jejak `./orku ir build/trap.ork` tetap mengandung `Binary`. Ketika dijalankan, pembagian menghasilkan R301. Ini membedakan operasi yang aman dilipat dari operasi yang harus mempertahankan waktu kegagalannya.

## Dari instruksi ke file

Buka [compiler.ork](../selfhost/compiler.ork). `emit` menulis byte ke buffer, `here` memberi posisi, dan `resolve` memperbaiki perpindahan relatif. `callUser` mencatat panggilan yang targetnya diselesaikan kemudian. `header` membuat ELF64. `writeProgram` menerbitkan hasil lewat file sementara. `execute` menjalankan image melalui memory file.

Periksa permission segmen. Kode biasa harus RX, data RW, stack tidak executable. Core biasa tidak membutuhkan INTERP. Jika memakai modul opsional seperti SQLite, telusuri [hostHeader](../selfhost/abi.ork) dan [pemuat pustaka](../selfhost/host.ork). Jangan memaksakan ekspektasi ELF statis pada jalur tersebut.

**Tugas sebelum mengubah emitter** Jalankan `python3 tests/backend.py` dan `python3 tests/native.py`. Tambahkan minimal satu hasil eksplisit. Kesamaan `run` dan `build` saja bisa menyembunyikan bug karena keduanya memakai backend yang sama.

---

[Membaca compiler](04-compiler.md) · [Indeks](../README.md#belajar-orku) · [Memori dan tugas paralel](06-runtime.md)
