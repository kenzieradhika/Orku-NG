# 03 · Tipe dan data

**Tujuan** Modelkan status, koleksi dan data yang boleh kosong. Ikuti perubahan nilai sebelum menebak apa yang dilakukan runtime.

## Program awal

```ork
enum Status { Baru, Lunas }
struct Buku { harga Int }
pertama[T](data: [T]): T -> data[0]

buku := Buku { harga: pertama([5000, 7000]) }
salinan := buku
salinan.harga += 1000
kupon: Option[Int] := none()
out buku.harga
out salinan.harga - valueOr(kupon, 0)
kupon = some(500)
out salinan.harga - valueOr(kupon, 0)
status := Status.Lunas
check status {
    Status.Baru => out "Belum dibayar"
    Status.Lunas => out "Sudah dibayar"
}
```

Harapkan `5000`, `6000`, `5500` dan `Sudah dibayar`. Pada deklarasi `salinan`, runtime menyalin record. Mengubah harga salinan tidak mengubah buku awal. `T` menghubungkan tipe elemen list dengan hasil fungsi. `pertama` tetap membutuhkan list berisi setidaknya satu elemen.

## Cari batas kontrak

Lakukan satu perubahan tiap percobaan dan pulihkan source sebelum percobaan berikutnya.

| Perubahan | Hasil yang diperiksa |
| --- | --- |
| Hilangkan anotasi dari `kupon: Option[Int] := none()` | E200 karena tipe isi belum diketahui |
| Ganti `some(500)` dengan `some(true)` | E200 karena tipe isi berubah |
| Tambahkan varian `Batal` tanpa memperbarui `check` | E203 karena ada varian tanpa cabang |
| Akses indeks 2 pada list dengan dua elemen | R303 ketika baris dijalankan |

Pemeriksaan enum dan fungsi generik berada di [types.ork](../selfhost/types.ork). Telusuri `enumDef`, `requireExhaustive`, `optionCall` dan `typedCall`. Untuk masalah salinan, lihat `duplicate` dan `member` di [values.ork](../selfhost/values.ork). Tipe yang belum diketahui secara statis masih dapat memicu error saat eksekusi.

```sh
./orku run examples/order.ork
python3 tests/core_types.py
python3 tests/repl.py
```

**Latihan** Tambahkan varian baru ke salinan [contoh pesanan](../examples/order.ork), lengkapi cabang yang hilang, lalu uji fungsi yang sama dengan list String dan Int.

---

[Menulis program Core](02-core.md) · [Indeks](../README.md#belajar-orku) · [Membaca compiler](04-compiler.md)
