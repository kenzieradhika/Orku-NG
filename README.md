# Orku NG

**0.1.0-beta.1-dev** · Orku Core dan compiler self-hosting untuk Node.js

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

## Beta.1 · Compiler dalam Orku

Lexer, parser, pemuat modul, pemeriksa tipe dan pembangkit JavaScript berada di [bootstrap/compiler](bootstrap/compiler). Di Linux x86-64, gunakan toolchain CLI utama, Python 3 dan Node.js untuk bootstrap awal.

```sh
make selfhost
node tools/orku-selfhost.cjs run examples/order.ork
node tools/orku-selfhost.cjs check bootstrap/compiler/compiler.ork
```

Setelah bootstrap, perintah di atas memakai compiler hasil kompilasi Orku dan runtime Node.js. Lihat [bukti tiga generasi dan batas target](docs/SelfHosting.md). Backend ELF dan Wasm di CLI utama masih memakai C++20.

## Fitur pengembangan

[CLI portabel](docs/Portable.md) menyediakan profil C++20 tanpa OpenSSL untuk interpreter dan compiler Wasm. Jalankan `make test-portable` untuk menguji host saat ini.

[WebAssembly alpha.9.1](docs/WebAssembly.md) mendukung Float, list, struct, enum, Option dan input interaktif. Coba `./orku build --target wasm examples/wasm.ork -o build/kuadrat.wasm` lalu `node tools/run-wasm.mjs build/kuadrat.wasm`. Uji dengan `make test-wasm`.

[HTTPS dan WebSocket](docs/Transport.md) mencakup contoh autentikasi bearer dengan token dari variabel lingkungan. Untuk membangun CLI siapkan juga OpenSSL 3, pkg-config dan dependensi statis OpenSSL. Pada Debian 13 gunakan `libssl-dev`, `pkg-config`, `zlib1g-dev` dan `libzstd-dev`. Perintah `make test` memakai executable `openssl` untuk membuat sertifikat sementara.

[API menu alpha.8](docs/Web.md) menunjukkan cara membuat, membaca, memperbarui, dan menghapus data di SQLite melalui HTTP lokal. Gunakan `./orku check examples/menu_api.ork` untuk memeriksa kode tanpa menjalankan server. Modul web, sqlite dan konversi JSON bertipe masih khusus interpreter. SQLite memerlukan `libsqlite3.so.0` dan glibc yang kompatibel untuk menjalankan contoh serta pengujian integrasi.

[Relasi SQLite dan adaptor PostgreSQL serta MySQL](docs/Databases.md) tersedia di interpreter. Tes server PostgreSQL dan MySQL masih menunggu lingkungan integrasi.

[Alat pengembangan alpha.7](docs/DeveloperTools.md) mencakup formatter, lint, pengujian, benchmark, dokumentasi, debugger, LSP, dan katalog paket berversi. Coba `./orku --help`, `./orku test` dan `./orku debug examples/order.ork` setelah menjalankan `make`.

[Perkembangan menuju 1.0](docs/Roadmap.md) memuat sintaks enum, struct, metode, generik, dan Option. Coba `./orku run examples/order.ork`.

Untuk mencoba tugas paralel dan penanganan error di program mandiri, jalankan `./orku build examples/tasks.ork -o build/tasks` lalu `./build/tasks`.

[Petunjuk dan batasan toolkit](docs/Toolkit.md) mencakup pustaka baru, impor antarberkas, paket lokal, penanganan error, tugas paralel, HTTP lokal, ekstensi VS Code dan bootstrap Seed. Coba `./orku run examples/project/main.ork` atau `./orku run examples/tasks.ork` setelah membangun CLI. Mulai alpha.6, `try`, `catch`, `raise` dan `together` bisa dikompilasi ke ELF Linux x86-64. HTTP masih khusus interpreter.

## Mulai di Linux

Target saat ini Linux x86-64. Jika sudah memiliki executable `orku`, langsung jalankan `./orku build main.ork`. CLI statis memuat backend dan runtime. Perintah build program tidak memerlukan g++, assembler, linker, PHP, Python, atau instalasi pustaka tambahan.

Untuk membangun ulang **compiler itu sendiri** dari source, siapkan GNU Make, GNU binutils, g++ dengan C++20 dan pustaka statis libstdc++ serta glibc. Pengujian lokal memakai GCC 14.2. Di Debian, paket `build-essential` menyediakan toolchain. Python 3 dipakai untuk pengujian. Tahap awal self-hosting memakai compiler ini untuk membuat executable pertama dari sumber Orku.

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

## Terminal interaktif

Jalankan `./orku repl` untuk mencoba kode tanpa membuat berkas. Contoh sesi berikut menampilkan prompt terminal dan hasilnya.

```text
orku> harga :: 5000
orku> jumlah := 4
orku> subtotal(a, b) -> a * b
orku> subtotal(harga, jumlah)
20000
orku> 2 times {
... jumlah = jumlah + 1
... }
orku> jumlah
6
orku> :quit
```

Ekspresi langsung menampilkan hasil, termasuk list, record, dan rentang. Gunakan `:vars` untuk melihat nama, tipe, dan nilai, `:cancel` untuk membatalkan masukan yang belum selesai, `:reset` untuk mengosongkan sesi, dan `:help` untuk bantuan. Ctrl+D pada baris kosong mengakhiri sesi. Prompt disembunyikan saat menerima masukan dari pipe.

Satu masukan selesai ketika semua kurung sudah tertutup dan baris tidak memerlukan lanjutan. Tulis `} otherwise {` pada baris yang sama. Impor dan definisi boleh ditambahkan selama sesi. Fungsi generik diperiksa saat dipanggil dengan tipe konkret. Aturan berkas `.ork` tetap berlaku di luar REPL.

Jika terjadi kesalahan, nilai sebelumnya tetap tersedia. Output yang sudah tercetak dan input yang sudah dibaca tidak bisa dibatalkan. Perintah `stop` mengakhiri sesi dengan status program. Sesi hanya tersimpan di memori.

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

### Jalur kompilasi

1. [Orku IR](src/ir.hpp) menurunkan AST yang sudah diperiksa ke operasi slot, label, lompatan, dan panggilan. Fungsi generik mendapat versi terpisah untuk setiap kombinasi tipe yang dipakai.
2. [Optimizer](src/optimizer.hpp) melipat operasi konstan Int dan Bool yang aman, menyederhanakan cabang konstan, membuang blok yang tidak terjangkau dan literal yang tidak dipakai. Operasi yang akan gagal tetap dieksekusi pada titik asal jika jalur itu diambil.
3. [Emitter x86-64](src/codegen.hpp) menulis instruksi mesin untuk cabang dan panggilan serta menyelesaikan alamat relatif. Ia menulis header ELF64, kode, data hanya baca, dan penanda stack non-eksekutabel. Target saat ini ELF statis dengan alamat tetap. Operasi nilai memakai panggilan langsung ke primitif runtime Orku.
4. [Runtime](src/native_runtime.cpp) memakai syscall Linux langsung untuk I/O, waktu dan memori. Setiap fungsi mempunyai frame privat. String, record, dan list memakai blok dengan penghitung referensi. Penulisan ke koleksi yang dibagi menyalin bagian yang diubah. Slot dilepas saat ditimpa atau ketika fungsi kembali. Linux mengambil kembali sisa alokasi ketika proses keluar.

Jalankan `./orku ir main.ork` untuk melihat IR setelah optimasi. Angka setelah opcode menunjukkan slot tujuan dan dua operand. Nilai -1 berarti tidak dipakai atau penanda khusus operasi tersebut. Kolom mode memilih varian operasi, imm membawa konstanta, target menunjuk label atau fungsi, dan @ mencatat lokasi sumber. Format ini untuk diagnosis dan dapat berubah.

Contoh `out 2 + 3 * 4` dilipat menjadi literal 14 dan operasi Print. Uji `out 1 / 0` tetap menghasilkan R301 saat dijalankan.

### Batas implementasi

Emitter menautkan blok kode runtime Orku yang dibangun sekali saat bootstrap. Runtime ditulis dalam subset C++ freestanding tanpa pustaka standar, memakai instruksi syscall x86-64. Compiler CLI sendiri masih mengandung pustaka statis bootstrap. Compiler Core dalam Orku memakai backend JavaScript terpisah. Alokasi mmap per blok, pemakaian slot sementara sampai akhir fungsi, dan representasi nilai berlabel masih perlu optimasi untuk beban besar.

Target teruji Linux x86-64. Belum ada cross-compilation, REPL, konkurensi, modul pihak ketiga, atau backend GPU. Berkas Loom lama menggunakan ekstensi sama dan tidak kompatibel dengan bahasa baru.

Implementasi alpha memiliki batas kedalaman evaluasi dan menyalin scope serta koleksi. Program rekursif dalam atau data besar dapat mencapai batas sumber daya. Kesesuaian penuh dengan draf, urutan pelaporan beberapa kesalahan, dan akurasi semua posisi diagnostik masih perlu diuji. Jalankan hanya program tepercaya. Baik interpreter maupun executable dapat mengakses berkas sesuai izin proses. Batas rekursi interpreter dan native dapat berbeda karena interpreter juga menghitung kedalaman ekspresi.

## Uji dan spesifikasi

```sh
make test
```

[44 kasus spesifikasi](tests/Orku-cases-v0.1.json) dan [20 regresi](tests/regression.py) masing-masing diperiksa dalam dua mode. Harness memakai direktori sementara, membandingkan stdout dan status, serta memeriksa kode diagnostik jika ada.

[Tes native](tests/native.py) memeriksa 64 kasus tersebut dan 8 program tambahan. Setiap program valid dipindahkan ke direktori terpisah, diperiksa dengan readelf dan dijalankan dengan PATH kosong setelah sumber dihapus. Harness membandingkan stdout, stderr dan status keluar dengan interpreter serta memastikan program yang gagal pemeriksaan statis tidak membuat executable.

[Regresi backend](tests/backend.py) juga menguji IR, build deterministik untuk input dan nama sumber yang sama, batas ruang alamat 8 MiB, representasi desimal, salinan bertingkat dan pembacaan UTF-8 lintas blok. Semua build dalam uji paritas native memakai PATH kosong.

Baca [spesifikasi 0.1.0-draft.1](docs/Orku-v0.1.md) untuk grammar dan perilaku yang dituju. Bab 14–16 membahas pengembangan lanjutan.
