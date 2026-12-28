# WebAssembly eksperimental

Compiler Linux x86-64 menghasilkan modul WebAssembly langsung dari IR yang sama dengan backend ELF. Modul membutuhkan runtime JavaScript Orku. Node.js hanya diperlukan saat menjalankan modul dan tes.

```sh
make
./orku build --target wasm examples/wasm.ork -o build/kuadrat.wasm
node tools/run-wasm.mjs build/kuadrat.wasm
make test-wasm
```

Contoh mencetak kuadrat 1 sampai 5 dan berakhir dengan `Total 55`. Tanpa `-o`, nama berkas berubah dari `.ork` menjadi `.wasm`. Build gagal mempertahankan modul yang lama. Perintah build tanpa target tetap menghasilkan ELF.

## Memanggil dari JavaScript

Di aplikasi yang menyediakan WebAssembly, BigInt dan TextDecoder, impor `runOrku` dari runtime/wasm.mjs. Contoh ini mengasumsikan modul disajikan melalui HTTP dan elemen keluaran sudah ada.

```js
import { runOrku } from "./runtime/wasm.mjs"

const response = await fetch("./kuadrat.wasm")
if (!response.ok) throw Error(response.statusText)
const output = document.querySelector("pre")
const status = await runOrku(await response.arrayBuffer(), line => {
    output.append(document.createTextNode(line + "\n"))
})
```

Fungsi menerima byte modul atau WebAssembly.Module yang telah dikompilasi. Setiap pemanggilan membuat instance baru. Nilai akhir adalah 0 atau status `stop`. Kesalahan runtime melempar Error dengan kode Orku tanpa lokasi sumber. Eksekusi program berlangsung sinkron setelah instansiasi. Untuk proses panjang di UI, gunakan worker.

## Input dan berkas

Runner Node membaca stdin saat program memanggil `ask`. Jalankan contoh berikut untuk mencoba masukan interaktif.

```sh
./orku build --target wasm examples/kasir.ork -o build/kasir.wasm
printf '4\n' | node tools/run-wasm.mjs build/kasir.wasm
```

Untuk `file.read("config.json")`, tambahkan `--file config.json` setelah nama modul. Opsi ini dapat diulang. Runner menyiapkan isi UTF-8 sebelum eksekusi. Hanya nama yang diberikan persis sama yang tersedia, sekalipun berkas lain ada di direktori kerja. Berkas yang tidak disediakan dapat ditangani lewat `else`. Path yang diberikan lewat CLI tetapi gagal dibaca menghentikan runner sebelum modul mulai.

Untuk pemanggilan melalui JS, argumen ketiga `runOrku` menerima objek dengan fungsi sinkron `ask(prompt)` yang mengembalikan teks atau null saat EOF, dan `files` berupa Map nama ke isi teks.

## Cakupan alpha.9.1

- Int, integer berukuran khusus, Float, Bool, String, Duration, perbandingan dan interpolasi. Operasi Float memakai f64 dengan pemeriksaan pembagi nol dan hasil tidak finit.
- Fungsi, rekursi, spesialisasi generik, variabel, percabangan, check, loop, times dan each untuk rentang Int inklusif serta list.
- List, struct, enum dan Option. Saat field atau elemen diubah, runtime menyalin kontainer di sepanjang jalur yang berubah untuk mempertahankan isi salinan lain dan snapshot each.
- Konversi int, len pada teks dan list, string.upper, lower, trim, at dan contains serta math.abs, sign, min dan max. Perubahan kapital mengikuti aturan ASCII Orku. Panjang dan indeks teks menghitung titik kode Unicode.
- Modul mengekspor run dan memory. Impor orku menyediakan tabel teks dan kontainer, I/O, sebagian operasi numerik terperiksa, kesalahan dan penghentian. Runtime menyimpan teks unik serta versi kontainer sampai eksekusi selesai. Loop yang berulang kali mengubah list besar dapat memakai banyak memori.
- Fitur di luar cakupan mencakup wait, exception, tugas, jaringan, database dan operasi berkas selain pembacaan yang disediakan host. Instruksi yang belum tersedia menghasilkan E021 atau E020 saat build. Batas awal adalah 1024 blok per fungsi.

## Bukti pengujian

Di Node.js 24.24.0 pada Linux x86-64, seluruh 44 kasus spesifikasi diuji. 32 program dijalankan dengan keluaran, diagnostik dan status yang diharapkan. 12 program ditolak sesuai diagnostik statis. tests/wasm.py juga membandingkan dengan interpreter, termasuk salinan bertingkat, angka batas, Unicode lebih dari satu halaman memori, rentang hingga Int maksimum, rekursi dan stop. Tes memeriksa hasil build deterministik dan perlindungan berkas. Browser, WASI dan platform lain belum diverifikasi.
