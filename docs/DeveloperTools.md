# Alat pengembangan Orku alpha.7

Bangun CLI dengan `make` di Linux x86-64. Jalankan `./orku --help` untuk daftar perintah. Contoh berikut dijalankan dari root repositori.

## Memformat dan memeriksa

```sh
./orku fmt examples/order.ork
./orku fmt --check examples/order.ork
./orku lint examples/order.ork
./orku doc examples/order.ork
```

- `fmt` mencetak hasil di stdout. `fmt -` membaca stdin. Opsi `--check` mengembalikan 1 jika format berbeda. Opsi `--write` mengganti satu berkas .ork setelah parse dan pemeriksaan urutan token, menolak symlink serta hard link. Formatter mempertahankan komentar dan baris ekspresi, memakai indentasi empat spasi dan akhir baris LF. Formatter belum memecah baris panjang.
- `lint` memeriksa tipe dan menandai penugasan ke diri sendiri (W101), kondisi literal tetap (W102), dan kode setelah perintah keluar langsung (W103). Status 0 berarti bersih, 1 ada peringatan, 2 terjadi kesalahan pemeriksaan. Aturan lint hanya memeriksa sumber yang diminta.
- `doc` mencetak Markdown berisi deklarasi tipe dan tanda tangan fungsi. Komentar `///` tepat di atas deklarasi ikut dicetak. Teks komentar diperlakukan sebagai Markdown dari pembuat sumber. Tinjau sebelum menerbitkan.
- `check --stdin path/main.ork` memeriksa teks dari stdin dengan lokasi berkas sebagai acuan impor. Tidak ada perintah di atas yang mengeksekusi program.

## Pengujian dan benchmark

```sh
./orku test
./orku test tests/order_test.ork
./orku bench examples/order.ork --runs 7
```

`test` memindai direktori `tests` atau direktori yang diberikan secara rekursif untuk nama berakhiran `_test.ork`. Satu berkas .ork dapat dijalankan langsung. Setiap tes berjalan di proses interpreter terpisah dengan direktori kerja pemanggil. Tes lulus bila status keluar 0. Gunakan `raise "alasan"` atau `stop 1` untuk kegagalan. Tes lain tetap dijalankan. Tidak menemukan tes menghasilkan status 2.

`bench` menjalankan interpreter 1–1000 kali, default 5. Nilai minimum, median dan maksimum menyertakan biaya mulai proses dan pemeriksaan tipe. Keluaran program dialihkan ke /dev/null dan status gagal menghentikan pengukuran. Untuk membandingkan jalur ELF dan interpreter gunakan `python3 tools/measure.py`.

Kedua perintah menjalankan program dengan stdin kosong. Keduanya tidak mengisolasi akses file, jaringan, atau efek lain, dan tidak memiliki timeout otomatis. Hanya gunakan kode tepercaya. Efek samping benchmark terjadi setiap iterasi.

## Debugger terminal

Jalankan `./orku debug examples/order.ork`. Debugger berhenti sebelum pernyataan pertama. Ketik perintah di prompt `debug>`. Program tetap membaca `ask` dari terminal yang sama.

| Perintah | Tindakan |
|---|---|
| `s` | Maju satu pernyataan, termasuk masuk blok fungsi |
| `b 24`, `d 24` | Pasang atau hapus breakpoint baris 24 |
| `c` | Lanjutkan sampai breakpoint berikutnya atau akhir program |
| `vars` | Tampilkan nama, tipe, dan nilai di scope aktif |
| `p pesanan` | Periksa satu nama tanpa evaluasi ekspresi |
| `q` | Akhiri sesi |

Breakpoint memakai nomor baris. Nomor yang sama pada modul lain dapat memicu breakpoint. Ekspresi satu baris di dalam fungsi dan tugas paralel tidak memiliki langkah terpisah.

## Ekstensi VS Code dan Language Server Protocol

Jalankan `make vsix` dan instal `build/orku-ng.vsix` melalui menu **Extensions → Install from VSIX**. Pastikan `orku` versi alpha.7 atau yang lebih baru ada di PATH proses editor, atau tetapkan variabel lingkungan `ORKU_BIN` ke jalur absolut executable. Di workspace tepercaya, buka .ork untuk diagnostik dan gunakan **Format Document**. Diagnostik dan pemformatan melalui CLI tidak memerlukan instalasi Node terpisah di VS Code.

Untuk editor dengan klien LSP, gunakan Node.js 18+ dan perintah `node /jalur/Orku-NG/editors/vscode/lsp.js`. Transport memakai stdin/stdout. Klien mengirim seluruh dokumen di setiap perubahan. Dukungan awal mencakup completion, format, serta diagnostik pertama dari compiler untuk URI file. Posisi LSP dihitung dalam unit UTF-16. Perubahan pada dokumen utama boleh belum tersimpan. Impor lain masih dibaca dari disk. Ukuran pesan dibatasi 8 MiB. Saran masih berbasis teks.

## Katalog paket berversi

Dari root repositori, gunakan direktori proyek baru dan direktori katalog yang sudah dibuat.

```sh
export PATH="$PWD:$PATH"
mkdir -p katalog contoh-katalog
orku pack examples/project/harga.ork 1.0.0 --registry katalog
orku list --registry katalog
cd contoh-katalog
orku init
orku add harga@1.0.0 --registry ../katalog
orku install
printf 'use harga\nout subtotal(5000, 4)\n' > main.ork
orku run main.ork
```

Katalog adalah direktori lokal atau direktori bersama yang dipasang di sistem berkas. Paket satu berkas hanya boleh berisi definisi dan impor bernama. `pack` memeriksa sintaks dan menolak penimpaan nama serta versi yang sudah terdaftar. Nomor harus berupa tiga bilangan desimal, tanpa awalan nol tambahan. `add` mencatat jalur versi tepat dalam manifest. `install` membaca sumber itu lagi dan menyimpan isinya di `orku.lock`. Perubahan eksternal ke isi katalog tidak dicegah. Gunakan sumber tepercaya dan periksa perubahan lock. Belum ada registry internet, resolusi rentang versi atau pemasangan otomatis dependensi transitif.

## Verifikasi

`make test test-editor vsix` menjalankan pengujian compiler dan CLI, memeriksa grammar, menjalankan server LSP lewat stdio, lalu membuat VSIX. Pengujian LSP memeriksa posisi error setelah emoji, pembaruan tanpa menulis ke disk, completion, format, dan shutdown. Tes ini tidak menjalankan antarmuka VS Code.
