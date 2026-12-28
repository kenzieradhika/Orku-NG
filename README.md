# Orku NG

**0.1.0-alpha.2** · Implementasi awal Orku Core untuk Linux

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

Gunakan GNU Make dan GCC dengan C++20 serta dukungan integer 128-bit. Pengujian lokal memakai g++ 14.2 pada Linux x86-64. Di Debian atau Ubuntu, paket `build-essential` menyediakan toolchain. Build memerlukan GNU binutils, g++ dan library statis libstdc++ serta glibc. Python 3 hanya diperlukan untuk pengujian.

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

## Kompilasi native

Dari root repositori setelah menjalankan `make`, coba perintah berikut.

```sh
export PATH="$PWD:$PATH"
cp examples/kasir.ork main.ork
orku build main.ork
printf '4\n' | ./main
```

Keluaran dengan input melalui pipe

```text
Jumlah buku? Gratis ongkir
Total Rp20000
```

Secara default executable dibuat di sebelah berkas sumber tanpa akhiran `.ork`. Untuk memilih nama dan lokasi sendiri, gunakan `orku build examples/kasir.ork -o build/kasir`. Direktori tujuan harus sudah ada. Build ulang mengganti keluaran Orku setelah kompilasi berhasil. Gunakan nama baru jika sudah ada berkas lain di tujuan.

Hasilnya ELF statis untuk arsitektur Linux host. Salin executable ke mesin Linux yang kompatibel dan pertahankan izin eksekusi. Saat dijalankan, program tidak membutuhkan source Orku, CLI, PHP, g++, atau instalasi runtime terpisah. Data eksternal seperti berkas yang dibaca dengan `file.read` tetap harus disediakan relatif terhadap direktori kerja proses.

## Fitur awal

- Variabel `:=`, konstanta `::`, anotasi tipe, aritmetika dengan pemeriksaan overflow.
- Fungsi `->`, `give`, rekursi bertipe, pipeline, interpolasi, dan input.
- `when`, `otherwise`, `check`, `times`, `each`, `loop`, `break`, dan `next`.
- List, record, rentang inklusif, durasi, `len`, `int`, modul `math` dan `file`.
- Diagnostik dengan kode, lokasi sumber dan pesan bahasa Indonesia.

## Cara kerja dan batasan

[Parser](src/parser.hpp) membentuk AST dari token. [Engine](src/engine.hpp) menelusuri AST untuk memeriksa tipe dan alur, kemudian mengevaluasi program jika diminta. [Operasi nilai](src/value.hpp) mendefinisikan aritmetika dan format keluaran. [CLI](src/main.cpp) mengatur berkas dan status proses.

[Backend native](src/codegen.hpp) menerjemahkan AST yang sudah diperiksa menjadi ekspresi, pemanggilan fungsi, cabang, dan loop C++ dengan urutan evaluasi eksplisit. [Driver build](src/build.hpp) memanggil g++ dengan optimasi O2 dan penautan statis. [Runtime](src/native_runtime.cpp) menyediakan operasi nilai, I/O, dan pemeriksaan kesalahan. Objek runtime dan deklarasi API dibundel ke dalam CLI saat make. Program hasil build langsung menjalankan kode mesin tanpa membaca AST.

Target teruji Linux x86-64. Belum ada cross-compilation, REPL, konkurensi, modul pihak ketiga, atau backend GPU. Berkas Loom lama menggunakan ekstensi sama dan tidak kompatibel dengan bahasa baru.

Implementasi alpha memiliki batas kedalaman evaluasi dan menyalin scope serta koleksi. Program rekursif dalam atau data besar dapat mencapai batas sumber daya. Kesesuaian penuh dengan draf, urutan pelaporan beberapa kesalahan, dan akurasi semua posisi diagnostik masih perlu diuji. Jalankan hanya program tepercaya. Baik interpreter maupun executable dapat mengakses berkas sesuai izin proses. Batas rekursi interpreter dan native dapat berbeda karena interpreter juga menghitung kedalaman ekspresi.

## Uji dan spesifikasi

```sh
make test
```

[44 kasus spesifikasi](tests/Orku-cases-v0.1.json) dan [20 regresi](tests/regression.py) masing-masing diperiksa dalam dua mode. Harness memakai direktori sementara, membandingkan stdout dan status, serta memeriksa kode diagnostik jika ada.

[Tes native](tests/native.py) memeriksa 64 kasus tersebut dan 8 program tambahan. Setiap program valid dipindahkan ke direktori terpisah, diperiksa dengan readelf dan dijalankan dengan PATH kosong setelah sumber dihapus. Harness membandingkan stdout, stderr dan status keluar dengan interpreter serta memastikan program yang gagal pemeriksaan statis tidak membuat executable.

Baca [spesifikasi 0.1.0-draft.1](docs/Orku-v0.1.md) untuk grammar dan perilaku yang dituju. Bab 14–16 membahas pengembangan lanjutan.
