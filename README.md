# Orku NG

**0.1.0-alpha.4-selfhost** · Linux x86-64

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

Compiler dan runtime utama ditulis dalam Orku. `make` memakai seed Orku untuk membangun compiler dari source, kemudian compiler itu mengompilasi dirinya kembali. Kedua hasil wajib identik. Proses ini tidak memanggil C++, assembler, atau linker eksternal.

Gunakan Linux x86-64 dengan GNU Make, coreutils, dan gzip. Tes juga memerlukan Python 3 dan readelf. Binary awal di [bootstrap](bootstrap/) adalah input tepercaya yang perlu diperiksa seperti toolchain lain. Baca [cara kerja self-hosting dan batasannya](docs/SelfHosting.md).

```sh
git clone https://github.com/kenzieradhika/Orku-NG.git
cd Orku-NG
make
./orku --version
./orku check examples/hello.ork
./orku ir examples/kasir.ork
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

## Source compiler

| Berkas | Tanggung jawab |
|---|---|
| [compiler.ork](selfhost/compiler.ork) | Lexer, profil System, panggilan, instruksi x86-64, ELF, dan CLI |
| [core.ork](selfhost/core.ork) | Pemeriksaan Core, ekspresi, cabang, loop, penurunan operasi dan pelipatan konstanta |
| [runtime.ork](selfhost/runtime.ork) | Alokasi, I/O, dan utilitas dasar |
| [values.ork](selfhost/values.ork) | Nilai Core, record, list, aritmetika, dan error |
| [float.ork](selfhost/float.ork) | Konversi desimal dan binary64 |

`orku ir` menampilkan jejak operasi saat compiler menurunkan kode. `orku run` mengompilasi program ke memori lalu mengeksekusinya dengan memfd_create dan execveat. Gunakan `orku build` jika lingkungan membatasi eksekusi dari memori. Selalu gunakan source tepercaya. Program dapat mengakses file dan syscall sesuai izin proses.

## Uji

```sh
make clean
make test
```

Tes meliputi tiga generasi compiler, perubahan sementara source compiler dan runtime, 44 kasus spesifikasi, 20 program regresi, kompilasi native, keluaran saat terjadi error, dan uji memori terbatas. Lihat [draf bahasa](docs/Orku-v0.1.md) dan [catatan implementasi](docs/SelfHosting.md). Belum semua aturan draf didukung. Fitur pada PR yang belum digabung berada di cabang masing-masing.

## Fitur percobaan pada cabang ini

Perintah `make` tetap membangun Orku mandiri. Jalankan `make preview` untuk membangun implementasi C++ cabang ini di `build/preview/orku` dan `make test-preview` untuk menguji fitur tambahannya. [Dokumentasi percobaan](docs/Preview.md) mengacu pada direktori `build/preview`. Fitur percobaan belum tersedia di compiler self-hosted.
