# Orku NG

**0.1.0-alpha.10** · Implementasi awal Orku Core untuk Linux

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

Target saat ini Linux x86-64. Jika sudah memiliki executable `orku`, langsung jalankan `./orku build main.ork`. CLI statis memuat backend dan runtime. Perintah build program tidak memerlukan g++, assembler, linker, PHP, Python, atau instalasi pustaka tambahan.

Untuk membangun ulang **compiler itu sendiri** dari source, siapkan GNU Make, GNU binutils, g++ dengan C++20 dan pustaka statis libstdc++ serta glibc. Pengujian lokal memakai GCC 14.2. Di Debian, paket `build-essential` menyediakan toolchain. Python 3 dipakai untuk pengujian. Orku masih memakai C++ sebagai bahasa bootstrap dan belum self-hosting.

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

Perintah `check` tidak menjalankan efek program. Saat pemeriksaan sukses, terminal tetap kosong dan status keluar 0. Perintah `run` menjalankan pemeriksaan yang sama sebelum eksekusi. Untuk mencoba kasir tanpa input interaktif, jalankan `printf '4\n' | ./orku run examples/kasir.ork`. Argumen setelah nama berkas diteruskan ke program dan dibaca lewat `os.args()`, misalnya `./orku run main.ork alpha beta`; executable native menerima argumen dengan cara yang sama.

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

- Variabel `:=`, konstanta `::`, penugasan gabungan `+=`, `-=`, `*=`, `/=`, `%=` (termasuk field dan elemen list, penggabungan String, serta `else` untuk ruas kanan yang bisa gagal), anotasi tipe, aritmetika dengan pemeriksaan overflow.
- Fungsi `->`, `give`, rekursi bertipe, pipeline, interpolasi, dan input.
- `when`, `otherwise`, `check`, `times`, `each`, `loop`, `break`, dan `next`.
- List, record, rentang inklusif, durasi, `len`, `int`, `str`, modul `math` dan `file`.
- Modul `text`: `trim`, `trimStart`, `trimEnd`, `upper`/`lower` (ASCII), `contains`, `starts`, `ends`, `indexOf`, `count`, `chars`, `repeat`, `split`, `join`, `replace`, `replaceFirst`, `replaceAll`, `normalize` (rapatkan spasi), `compare`, `equalsIgnoreCase`, `slice` (Result, indeks karakter UTF-8, indeks negatif dihitung dari akhir), `padStart`/`padEnd` (Result), `lines`, `splitLines`, `words`. Pemisah kosong pada `split` gagal sebagai Result.
- Modul `file`: `read`, `exists`, `write`, `append`, `remove`, `isDir`, `size` (Result[Int]), `rename` (Result[Bool]), `mkdir`, `removeDir`, `listDir`, `copy`, `lines`, `walk`, `glob` (Result). `write`, `append`, `remove`, `mkdir`, `removeDir`, `listDir`, `copy`, `lines`, `walk`, dan `glob` menghasilkan Result; `listDir`/`lines`/`walk`/`glob` berupa list String.
- Modul `json`: `parse` (Result[Json]), `stringify`, `kind`, `get`, `at`, `len`, `has`, `asString`, `asInt`, `asFloat`, `asBool` (Result). Objek diurutkan menurut kunci saat di-stringify; nilai yang tidak cocok dikembalikan sebagai `null` oleh `get`/`at` atau gagal sebagai Result oleh `as*`.
- Modul `math`: `abs`, `min`, `max` (Int dan Float), `gcd`, `lcm`, `sign`, `powInt`, `isqrt`, `floor`, `ceil`, `round`, `trunc` (Float), `sqrt`, `pow`, `clamp` (Result untuk `sqrt`/`pow`). Modul `time`: `now`, `monotonic`, `nowSeconds`, `sleep`, `iso`, `parseIso` (Result[Int]).
- Modul `list`: `reverse`, `concat`, `append`, `slice` (Result), `sortInt`, `sortString`, `sortFloat`, `sortIntDesc`, `sortStringDesc`, `sortFloatDesc`, `contains`, `sum`, `flatten`, `unique`, `indexOf`, `min`, `max`, `insert`, `removeAt`, `chunk` (Result), `binarySearch`.
- Modul `path`: `join`, `dirname`, `basename`, `ext`, `isAbs` (gaya POSIX).
- Modul `os`: `env`, `cwd`, `args`, `setEnv`, `unsetEnv`, `chdir`. Modul `random`: `seed`, `bool`, `int` (Result), `float`. Modul `hex`: `encode`, `decode` (Result).
- Modul `base64`: `encode`, `decode` (Result). Modul `url`: `encode`, `decode` (Result).
- Diagnostik dengan kode, lokasi sumber, baris sumber dan penanda `^` (interpreter dan native) serta pesan bahasa Indonesia. CLI menyediakan `--help`/`-h` dan `--version`/`-V`, dan menolak kombinasi argumen yang tidak didukung.

## Cara kerja dan batasan

[Parser](src/parser.hpp) membentuk AST dari token. [Engine](src/engine.hpp) menelusuri AST untuk memeriksa tipe dan alur, kemudian mengevaluasi program jika diminta. [Operasi nilai](src/value.hpp) mendefinisikan aritmetika dan format keluaran. [CLI](src/main.cpp) mengatur berkas dan status proses.

### Jalur kompilasi

1. [Orku IR](src/ir.hpp) menurunkan AST yang sudah diperiksa ke operasi slot, label, lompatan, dan panggilan. Fungsi generik mendapat versi terpisah untuk setiap kombinasi tipe yang dipakai.
2. [Optimizer](src/optimizer.hpp) melipat operasi konstan Int, Bool, Float, String, dan negasi yang aman, menyederhanakan cabang konstan, membuang blok yang tidak terjangkau dan literal/teks yang tidak dipakai. Operasi yang akan gagal tetap dieksekusi pada titik asal jika jalur itu diambil.
3. [Emitter x86-64](src/codegen.hpp) menulis instruksi mesin untuk cabang dan panggilan serta menyelesaikan alamat relatif. Ia menulis header ELF64, kode, data hanya baca, dan penanda stack non-eksekutabel. Target saat ini ELF statis dengan alamat tetap. Operasi nilai memakai panggilan langsung ke primitif runtime Orku.
4. [Runtime](src/native_runtime.cpp) memakai syscall Linux langsung untuk I/O, waktu dan memori. Setiap fungsi mempunyai frame privat. String, record, dan list memakai blok dengan penghitung referensi. Penulisan ke koleksi yang dibagi menyalin bagian yang diubah. Slot dilepas saat ditimpa atau ketika fungsi kembali. Linux mengambil kembali sisa alokasi ketika proses keluar.

Jalankan `./orku ir main.ork` untuk melihat IR setelah optimasi. Angka setelah opcode menunjukkan slot tujuan dan dua operand. Nilai -1 berarti tidak dipakai atau penanda khusus operasi tersebut. Kolom mode memilih varian operasi, imm membawa konstanta, target menunjuk label atau fungsi, dan @ mencatat lokasi sumber. Format ini untuk diagnosis dan dapat berubah.

Contoh `out 2 + 3 * 4` dilipat menjadi literal 14 dan operasi Print. Uji `out 1 / 0` tetap menghasilkan R301 saat dijalankan.

### Batas implementasi

Emitter menautkan blok kode runtime Orku yang dibangun sekali saat bootstrap. Runtime ditulis dalam subset C++ freestanding tanpa pustaka standar, memakai instruksi syscall x86-64. Compiler CLI sendiri masih mengandung pustaka statis bootstrap. Repositori belum memiliki compiler yang ditulis seluruhnya dalam Orku. Alokasi mmap per blok, pemakaian slot sementara sampai akhir fungsi, dan representasi nilai berlabel masih perlu optimasi untuk beban besar.

Target teruji Linux x86-64. Belum ada cross-compilation, REPL, konkurensi, modul pihak ketiga, atau backend GPU. Berkas Loom lama menggunakan ekstensi sama dan tidak kompatibel dengan bahasa baru.

Implementasi alpha memiliki batas kedalaman evaluasi dan menyalin scope serta koleksi. Program rekursif dalam atau data besar dapat mencapai batas sumber daya. Kesesuaian penuh dengan draf, urutan pelaporan beberapa kesalahan, dan akurasi semua posisi diagnostik masih perlu diuji. Jalankan hanya program tepercaya. Baik interpreter maupun executable dapat mengakses berkas sesuai izin proses. Batas rekursi interpreter dan native dapat berbeda karena interpreter juga menghitung kedalaman ekspresi.

## Uji dan spesifikasi

```sh
make test
```

[44 kasus spesifikasi](tests/Orku-cases-v0.1.json) dan [102 regresi](tests/regression.py) masing-masing diperiksa dalam dua mode. Harness memakai direktori sementara, membandingkan stdout dan status, serta memeriksa kode diagnostik jika ada.

[Tes native](tests/native.py) memeriksa 132 program statis valid dan 22 program yang ditolak. Setiap program valid dipindahkan ke direktori terpisah, diperiksa dengan readelf dan dijalankan dengan PATH kosong setelah sumber dihapus. Harness membandingkan stdout, stderr dan status keluar dengan interpreter serta memastikan program yang gagal pemeriksaan statis tidak membuat executable.

[Regresi backend](tests/backend.py) juga menguji IR, build deterministik untuk input dan nama sumber yang sama, batas ruang alamat 8 MiB, representasi desimal, salinan bertingkat dan pembacaan UTF-8 lintas blok. Semua build dalam uji paritas native memakai PATH kosong.

Baca [spesifikasi 0.1.0-draft.1](docs/Orku-v0.1.md) untuk grammar dan perilaku yang dituju. Bab 14–16 membahas pengembangan lanjutan.
