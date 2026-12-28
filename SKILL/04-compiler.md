# 04 · Membaca compiler

**Tujuan** Temukan tahap yang harus diperbaiki dari satu gejala. Hindari mengubah lexer, pemeriksa tipe dan runtime sekaligus.

## Telusuri satu baris

```ork
harga := 5000
out harga + 2 * 3
```

Hasilnya `5006`. Baca [compiler.ork](../selfhost/compiler.ork) dan [core.ork](../selfhost/core.ork) berdampingan.

1. `main` memilih subperintah dan path. `compile` memproses runtime terlebih dahulu, lalu input pengguna. Pastikan kamu memeriksa token dari source yang benar.
2. `lexSource` membentuk rantai token. Simpul menyimpan teks pada offset 0, baris pada 8, tautan berikutnya pada 16, jenis pada 24, awal baris pada 32, dan awal token pada 40. Offset ini adalah detail implementasi alpha.11.
3. `coreDefs` membaca impor, tipe dan fungsi. `coreRoot` memasuki pernyataan tingkat atas. `lowerStmt` memilih deklarasi atau `out`.
4. `setCore` membuat binding. Pada baris kedua, `coreAtom` menemukan nama dan `coreExpr` membandingkan prioritas operator. Perkalian dievaluasi sebelum penjumlahan.
5. `combine` menghasilkan panggilan `opValue` untuk operasi yang tersisa. `printValue` merender nilai. Pelipatan konstanta bisa menghilangkan sebagian operasi.

## Contoh diagnosis

Ubah `harga` pada baris kedua menjadi `hargaa`. Jalankan `./orku check build/latihan.ork` setelah menyimpan perubahan di file itu. E101 harus menunjuk nama yang tidak dikenali. Jika kode error benar tetapi posisi salah, periksa penyimpanan awal baris serta `err`. Jika nama valid tetap ditolak, telusuri `lookupCore` dan pergantian scope.

**Latihan agen** Uji lagi dengan string berisi emoji sebelum nama yang salah. Compiler menghitung posisi karakter, sedangkan editor memakai unit UTF-16. Bandingkan [service.js](../editors/vscode/service.js) dan [tes LSP](../tests/lsp.py) sebelum mengubah kolom.

```sh
printf 'out "🙂" + hilang\n' | ./orku check --stdin latihan.ork
python3 tests/lsp.py
```

Baris pertama memang harus gagal. Baris kedua harus lulus. Jangan meneruskan keluaran debug ke stdout CLI karena pengguna dan editor bergantung pada formatnya.

---

[Tipe dan data](03-tipe.md) · [Indeks](../README.md#belajar-orku) · [IR dan executable ELF](05-elf.md)
