# 06 · Memori dan tugas paralel

**Tujuan** Pahami nilai Core, alamat System, dan batas pemulihan error.

## Perubahan yang dibatalkan

```ork
stok := [2, 4]
try {
    stok[0] = 99
    raise "batalkan"
} catch pesan {
    out pesan
}
out stok[0]
```

Hasilnya `R308 batalkan` lalu `2`. Di [control.ork](../selfhost/control.ork), `lowerTry` menyimpan salinan binding yang dapat diubah. Lihat `installHandler` dan `throwText` di [tasks.ork](../selfhost/tasks.ork) untuk memahami lompatan ke blok penanganan. Keluaran terminal atau perubahan file sebelum `raise` tidak otomatis dibatalkan.

## Memori tingkat rendah

```ork
use system
p := alloc(64)
store(p, 42)
out load(p)
release(p, 64)
```

Di System, `p` adalah alamat dan `load` membaca satu word. Lepaskan blok dengan ukuran yang sama dan jangan akses lagi sesudahnya. Di Core, `box` menyimpan tag dan payload. `pool` mengalokasikan ruang secara bertahap. Nilai di arena bukan blok mandiri yang boleh diberikan ke `release`.

**Latihan** Bandingkan `a := [1,2]`, `b := a`, lalu `b[0] = 9`. Periksa bahwa `a[0]` tetap 1. Jika data ikut berubah, mulai dari `duplicate` di [values.ork](../selfhost/values.ork).

## Menjalankan tugas

```sh
./orku run examples/tasks.ork
python3 tests/runtime.py
```

Dua baris penyelesaian boleh bertukar urutan. Pesan dari blok `catch` muncul setelah keduanya selesai. Setiap tugas berjalan dalam proses terpisah. Jangan mengasumsikan perubahan binding anak terlihat di induk. `ask` dalam tugas dan `together` bertingkat ditolak saat runtime.

**Saat meninjau perubahan** Periksa jalur keluar normal, `give`, `break`, `next`, exception bertingkat dan kegagalan membuat proses. Tes harus membuktikan semua anak ditunggu dan descriptor ditutup, termasuk saat satu tugas gagal.

---

[IR dan executable ELF](05-elf.md) · [Indeks](../README.md#belajar-orku) · [Menambah pustaka standar](07-pustaka.md)
