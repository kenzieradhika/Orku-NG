# Proyek Orku NG

Fitur eksperimental pada Linux x86-64. Spesifikasi Core 0.1.0-draft.1 tetap menjadi acuan program lama. Jalankan hanya sumber tepercaya. Perintah test dan bench mengeksekusi program dengan izin proses biasa.

## Buat dan jalankan

Dari root repo, setelah make:

```sh
export PATH="$PWD:$PATH"
orku new toko
cd toko
orku check
orku run
orku build -o kasir
./kasir
```

Gunakan `orku init` di direktori yang sudah ada. CLI mempertahankan main.ork yang sudah ada dan menolak menimpa orku.toml. Tanpa argumen file, CLI mencari orku.toml di direktori kerja lalu memakai main.ork jika manifest tidak ada. Argumen file selalu diutamakan.

Subset TOML yang diterima hanya satu kunci `entry = "src/main.ork"` berupa jalur relatif dalam proyek. Baris kosong dan komentar satu baris berawalan # diterima. Belum ada resolusi paket atau lockfile.

## Modul lokal dan enum

Simpan sebagai status.ork:

```ork
enum Status { Draft, Published }

visible(s: Status): Bool -> s == Status.Published
```

Simpan di sebelahnya sebagai main.ork:

```ork
use "status.ork"

out visible(Status.Published)
```

Impor memakai jalur relatif terhadap file pengimpor. Jalur dapat menjangkau direktori induk. Pembacaan data dengan file.read tetap relatif terhadap direktori kerja. Impor mendahului deklarasi. Setiap modul hanya boleh berisi impor, fungsi, enum dan tipe record. Semua nama termasuk modul bawaan berbagi satu ruang nama. Dua cabang boleh mengimpor modul yang sama. Impor melingkar atau rantai melebihi 64 file memicu E105. Pernyataan di tingkat atas modul memicu E106.

Enum tanpa muatan mendukung anotasi, fungsi, list, ==, != dan pola check dengan cabang default. Lihat [contoh status](../examples/status.ork). Cetak teks hasil pencocokan untuk menampilkan status.

## Pustaka

| Fungsi | Hasil |
|---|---|
| string.trim(s) | String tanpa whitespace ASCII di kedua ujung |
| string.byteLen(s) | Jumlah byte UTF-8 |
| string.byteAt(s, i) | Byte 0–255 dari indeks nol, atau -1 di luar batas |
| json.quote(s) | Literal string JSON termasuk tanda kutip dan escape karakter kontrol |
| file.exists(path) | Bool sesuai pemeriksaan akses F_OK, termasuk false saat jalur tidak dapat diakses |
| time.nowMillis() | Waktu Unix dalam milidetik |

Gunakan `use string`, `use json`, `use file` atau `use time` sesuai fungsi. json.quote hanya menangani string. [Contoh lexer](../examples/bootstrap/lexer.ork) mengenali identifier ASCII, bilangan bulat, := dan +. Compiler utama masih ditulis dalam C++20.

## Alat pengembangan

- `orku repl` menerima satu pernyataan per baris. Gunakan `out` untuk menampilkan hasil, `:reset` untuk menghapus sesi dan `:quit` untuk keluar. Definisikan fungsi sebelum pernyataan. Riwayat diperiksa ulang tanpa menjalankan ulang efek sebelumnya. Impor berkas hanya tersedia di mode file.
- `orku fmt [file]` merapikan indentasi empat spasi, whitespace di akhir baris dan LF pada satu file. Gunakan `--check` di akhir untuk memeriksa tanpa menulis. `orku lint` menggabungkan pemeriksaan tipe dengan pemeriksaan format berkas utama.
- `orku test` menjalankan tests/**/*_test.ork berurutan dalam proses terpisah dengan direktori kerja yang sama. Status nol berarti lulus. Contoh asersi `when 2 + 2 != 4 { stop 1 }`. Gunakan `orku test file.ork` untuk satu kasus. Tidak ada timeout bawaan.
- `orku doctor` menampilkan target, ukuran runtime dan entry. `orku explain E105` memberi penjelasan untuk pilihan kode diagnostik.
- `orku run main.ork --profile` dan `orku bench main.ork` mengukur satu eksekusi interpreter setelah pemeriksaan. Peak RSS mencakup seluruh proses. Untuk benchmark native jalankan `python3 benchmarks/native.py ./orku`. Skrip mengukur median sepuluh proses setelah pemanasan, termasuk startup dan I/O.
- Runtime native menyimpan maksimal satu frame kosong berukuran hingga 4096 byte per pemanggil aktif. Pemakaian ulang memerlukan jumlah slot yang sama. Blok data string dan koleksi tetap memakai mmap.

## VS Code

Jalankan dari root repo dengan `code --extensionDevelopmentPath="$PWD/editors/vscode" .`. Buka file .ork untuk penyorotan sintaks, saran kata dan hover statis. Isi pengaturan pengguna `orku.compilerPath` dengan jalur absolut ke binary tepercaya untuk menjalankan check saat menyimpan di workspace tepercaya. Diagnostik dari file impor muncul sebagai peringatan. Ekstensi ini belum memakai LSP.
