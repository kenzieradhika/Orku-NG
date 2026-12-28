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

## Cakupan saat ini

- Int bertanda 64 bit, Bool, String, Duration, perbandingan, interpolasi dan operasi aritmetika dengan pemeriksaan overflow.
- Fungsi skalar, pemanggilan rekursif, spesialisasi generik skalar, variabel, percabangan, check, loop, times dan each untuk rentang Int inklusif.
- len pada teks, string.upper, lower, trim, at dan contains serta math.abs, sign, min dan max. Perubahan kapital mengikuti aturan ASCII Orku. Panjang dan indeks teks menghitung titik kode Unicode.
- Modul mengekspor run dan memory. Impor orku menyediakan tabel teks, keluaran, perkalian terperiksa, kesalahan dan penghentian. Tabel menyimpan setiap teks unik sampai eksekusi selesai. Pemakaian memori dapat meningkat dalam loop yang menghasilkan teks baru.
- Fitur di luar cakupan mencakup Float, bilangan berukuran khusus, list, record, Option, input, file, penanganan exception, tugas, jaringan dan database. Instruksi yang belum tersedia menghasilkan E021 atau E020 saat build. Batas awal adalah 1024 blok per fungsi.

## Bukti pengujian

Di Node.js 24.24.0 pada Linux x86-64, dari 44 kasus spesifikasi, 21 berjalan dengan keluaran dan status yang diharapkan, 12 ditolak sesuai diagnostik statis dan 11 ditolak karena fitur belum tersedia. Lihat daftar eksplisit di tests/wasm.py. Tes tambahan membandingkan dengan interpreter, termasuk Unicode lebih dari satu halaman memori, rentang hingga Int maksimum, rekursi, overflow, pembagian nol dan stop. Tes juga memeriksa hasil build deterministik dan perlindungan berkas. Browser, runtime WASI dan platform lain belum diverifikasi.
