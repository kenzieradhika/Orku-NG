# Orku NG

**0.1.0-alpha.1** · Implementasi awal Orku Core untuk Linux

Orku membaca program `.ork` tanpa PHP. Tulis skrip langsung di tingkat berkas, beri anotasi tipe saat diperlukan, dan periksa program sebelum menjalankannya.

```ork
harga :: 5000
jumlah := 4
total := harga * jumlah

check total {
    >= 20000 => out "Gratis ongkir"
    _        => out "Tarif biasa"
}
out "Total Rp{total}"
```

```text
Gratis ongkir
Total Rp20000
```

## Mulai di Linux

Gunakan GNU Make dan GCC dengan C++20 serta dukungan integer 128-bit. Pengujian lokal memakai g++ 14.2 pada Linux x86-64. Di Debian atau Ubuntu, paket `build-essential` menyediakan toolchain. Python 3 hanya diperlukan untuk pengujian.

```sh
git clone https://github.com/kenzieradhika/Orku-NG.git
cd Orku-NG
make
./orku --version
./orku check examples/hello.ork
./orku run examples/hello.ork
./orku run examples/kasir.ork
./orku run examples/nilai.ork
```

Perintah `check` tidak menjalankan efek program. Saat pemeriksaan sukses, terminal tetap kosong dan status keluar 0. Perintah `run` menjalankan pemeriksaan yang sama sebelum eksekusi. Untuk mencoba kasir tanpa input interaktif, jalankan `printf '4\n' | ./orku run examples/kasir.ork`.

## Fitur awal

- Variabel `:=`, konstanta `::`, anotasi tipe, aritmetika dengan pemeriksaan overflow.
- Fungsi `->`, `give`, rekursi bertipe, pipeline, interpolasi, dan input.
- `when`, `otherwise`, `check`, `times`, `each`, `loop`, `break`, dan `next`.
- List, record, rentang inklusif, durasi, `len`, `int`, modul `math` dan `file`.
- Diagnostik dengan kode, lokasi sumber dan pesan bahasa Indonesia.

## Cara kerja dan batasan

[Parser](src/parser.hpp) membentuk AST dari token. [Engine](src/engine.hpp) menelusuri AST untuk memeriksa tipe dan alur, kemudian mengevaluasi program jika diminta. [Operasi nilai](src/value.hpp) mendefinisikan aritmetika dan format keluaran. [CLI](src/main.cpp) mengatur berkas dan status proses.

`make` menghasilkan executable **interpreter** Orku. Versi ini belum menghasilkan executable native dari program pengguna. Belum ada `orku build`, REPL, konkurensi, modul pihak ketiga, atau backend GPU. Berkas Loom lama menggunakan ekstensi sama dan tidak kompatibel dengan bahasa baru.

Implementasi alpha memiliki batas kedalaman evaluasi dan menyalin scope serta koleksi. Program rekursif dalam atau data besar dapat mencapai batas sumber daya. Kesesuaian penuh dengan draf, urutan pelaporan beberapa kesalahan, dan akurasi semua posisi diagnostik masih perlu diuji. Jalankan hanya program tepercaya. Interpreter tidak mengisolasi akses berkas host.

## Uji dan spesifikasi

```sh
make test
```

[44 kasus spesifikasi](tests/Orku-cases-v0.1.json) dan [20 regresi](tests/regression.py) masing-masing diperiksa dalam dua mode. Harness memakai direktori sementara, membandingkan stdout dan status, serta memeriksa kode diagnostik jika ada.

Baca [spesifikasi 0.1.0-draft.1](docs/Orku-v0.1.md) untuk grammar dan perilaku yang dituju. Bab 14–16 membahas pengembangan lanjutan.
