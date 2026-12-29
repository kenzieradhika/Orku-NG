# WebAssembly dengan WASI Preview 1

```sh
make
./orku build --target wasm examples/wasm.ork -o build/squares.wasm
wasmtime build/squares.wasm
```

Baris terakhir memerlukan mesin Wasm yang mendukung WASI seperti Wasmtime. Program menghitung kuadrat 1 sampai 5 dan menutup keluaran dengan `Total 55`. Perintah build juga menerima `--target wasm` setelah nama source. Tanpa `-o`, output mengikuti nama source dengan ekstensi `.wasm`.

## Izin file

Modul mengekspor `memory` dan `_start`. Impor hanya berasal dari `wasi_snapshot_preview1`. Input dan output memakai stdin, stdout dan stderr host. Aplikasi tidak mendapat direktori host secara otomatis. Untuk `file.read`, berikan satu direktori kerja khusus pada descriptor 3. Tempatkan hanya salinan file yang boleh dibaca di sana.

```sh
make portable
mkdir -p build/demo-wasi
cp examples/order.ork build/demo-wasi/main.ork
cd build/demo-wasi
wasmtime --dir . ../orku.wasm check main.ork
wasmtime --dir . ../orku.wasm run main.ork
wasmtime --dir . ../orku.wasm build --target wasm main.ork
wasmtime main.wasm
```

Kedua perintah yang menjalankan program mencetak `Buku`, `Sudah dibayar`, `20000`, dan `17500`. CLI compiler memerlukan hak membuat file untuk build. Gunakan direktori baru agar tidak terjadi benturan nama. Untuk penggunaan di browser, sediakan host WASI sendiri. Browser belum diuji.

## Dari source ke modul

[wasm.ork](../selfhost/wasm.ork) menyusun bagian tipe, impor, fungsi, memori, ekspor, kode dan data. Representasi nilai Core tetap memakai word 64 bit. Adapter [wasi.ork](../selfhost/wasi.ork) menangani alamat memori 32 bit dan deskriptor file. Batas memori linear 512 MiB per instance. Alokasi arena berlaku sampai instance berakhir.

## Verifikasi

```sh
python3 -m pip install wasmtime==51.0.0
make test-wasm test-portable
```

Binding Wasmtime Python digunakan oleh tes. Tes menjalankan modul, membandingkan keluaran serta diagnostik, memeriksa penolakan file tanpa izin, dan membangun tiga generasi compiler. Tes perubahan source mengganti versi pada salinan sementara, menjalankan hasilnya lalu memulihkan source dan memeriksa byte asli. Tes lintas target juga membandingkan compiler hasil WASI dengan yang dibangun langsung dari Linux.
