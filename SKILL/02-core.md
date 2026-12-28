# 02 · Menulis program Core

**Tujuan** Ubah perhitungan tetap menjadi program yang menerima masukan dan menangani kegagalan.

## Mulai dari nilai tetap

```ork
harga :: 5000
jumlah := 4
jumlah += 1
out harga * jumlah
```

Hasilnya `25000`. `::` menetapkan konstanta, `:=` membuat binding, sedangkan `+=` memperbarui nilai. Coba ganti baris ketiga menjadi `harga += 1`. Pemeriksa harus mengembalikan E103. Pulihkan baris itu sebelum langkah berikutnya.

## Pindahkan aturan ke fungsi

Simpan versi ini sebagai `build/belanja.ork`.

```ork
subtotal(harga: Int, jumlah: Int): Int -> harga * jumlah

jumlah := ask "Jumlah? " |> int else {
    out "Masukkan angka bulat"
    stop 2
}
when jumlah <= 0 {
    out "Jumlah harus positif"
    stop 1
}
total := subtotal(5000, jumlah)
check total {
    >= 20000 => out "Gratis ongkir"
    _ => out "Tarif biasa"
}
out "Total Rp{total}"
```

`ask` mengembalikan teks. Pipeline meneruskan teks ke `int`. Jika konversi gagal, blok `else` harus menghentikan jalur yang tidak memiliki nilai sah. `when` berikutnya menangani angka yang berhasil dibaca tetapi tidak memenuhi aturan toko.

```sh
printf '4\n' | ./orku run build/belanja.ork
printf '0\n' | ./orku run build/belanja.ork
printf 'abc\n' | ./orku run build/belanja.ork
```

| Input | Hasil setelah prompt | Status |
| --- | --- | --- |
| 4 | Gratis ongkir, lalu Total Rp20000 | 0 |
| 0 | Jumlah harus positif | 1 |
| abc | Masukkan angka bulat | 2 |

**Latihan** Ubah batas gratis ongkir menjadi 25000. Bandingkan hasil input 4 dan 5. Bila kedua hasil sama, periksa urutan cabang dan operator perbandingan. Bandingkan dengan [kasir asli](../examples/kasir.ork).

**Untuk agen** Saat mengubah semantik pipeline, periksa `coreExpr` dan `callCore` di [core.ork](../selfhost/core.ork). Tambahkan kasus dengan efek samping untuk membuktikan ruas kiri hanya dievaluasi satu kali.

---

[Mulai dari checkout bersih](01-mulai.md) · [Indeks](../README.md#belajar-orku) · [Tipe dan data](03-tipe.md)
