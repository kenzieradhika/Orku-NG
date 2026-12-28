# Relasi SQLite dan adaptor SQL

Fitur ini tersedia di interpreter Linux. `check` memeriksa tipe tanpa koneksi. Backend ELF menolak panggilan ini dengan E020.

## Membaca relasi SQLite

Jalankan `./orku run examples/relations.ork` di direktori kerja yang boleh menampung `relasi-demo.db`. Migrasi mengisi kategori Minuman, menu dan label. Menjalankan lagi memakai data yang sudah ada.

| Panggilan | Hasil |
|---|---|
| `sqlite.hasMany(db, "menu", "kategori_id", kategori, model)` | Daftar Menu dengan kategori_id sama dengan kategori.id |
| `sqlite.belongsTo(db, "kategori", "kategori_id", menu, kategori)` | Option[Kategori], kosong jika kunci NULL atau induk tidak ada |
| `sqlite.manyToMany(db, "label", "menu_label", "menu_id", "label_id", menu, label)` | Daftar Label melalui menu_label |

Argumen terakhir adalah contoh record untuk tipe tujuan. Gunakan tabel dengan kunci primer id Int. Kunci asing pada record anak dapat berupa Int atau Option[Int]. Setiap pemanggilan membaca paling banyak satu SELECT dengan parameter terikat. Daftar diurutkan menurut id tujuan. Pakai pasangan kunci unik di tabel penghubung untuk mencegah duplikat. Relasi ini belum mengatur penyimpanan otomatis record terkait.

## PostgreSQL dan MySQL lokal

Gunakan libpq.so.5 untuk PostgreSQL dan libmariadb.so.3 untuk MySQL. Driver dimuat saat operasi pertama. Gunakan server uji di 127.0.0.1 dengan akun berizin terbatas. Adaptor tidak mengatur verifikasi TLS. Setiap panggilan membuka koneksi sendiri sehingga sesi, transaksi dan tabel sementara tidak dibagikan.

| Contoh | Awalan profil | Port bawaan | Penanda parameter |
|---|---|---|---|
| examples/postgres.ork | ORKU_PG | 5432 | $1, $2 |
| examples/mysql.ork | ORKU_MY | 3306 | ?, ? |

Sediakan variabel lingkungan berakhiran `_DATABASE`, `_USER`, `_PASSWORD` dan bila perlu `_PORT` untuk tiap awalan, misalnya `ORKU_PG_DATABASE`. Jangan simpan kredensial di kode. Pilih profil dan SQL dari sumber tepercaya. Masukkan data pengguna hanya lewat daftar parameter.

```orku
use postgres
out postgres.query("ORKU_PG", "SELECT $1::text AS nama", ["Kopi"])
```

- `query` menghasilkan String JSON berisi daftar objek. Nilai non-NULL berupa teks UTF-8, termasuk angka. SQL NULL menjadi JSON null. Gunakan alias kolom unik.
- `exec` menghasilkan Int jumlah baris terdampak. Gunakan untuk pernyataan tanpa hasil tabular. Kedua operasi memeriksa bentuk hasil setelah eksekusi sehingga kesalahan bentuk tidak membatalkan perubahan.
- Parameter opsional berupa list homogen String, bilangan, Bool atau Option dari tipe tersebut. Nilai dikirim sebagai teks atau NULL. Gunakan konversi SQL eksplisit bila diperlukan. PostgreSQL memakai PQexecParams dan MySQL memakai PREPARE lalu EXECUTE USING.
- Maksimum 1024 parameter, 1 MiB SQL, 1 MiB total isi parameter dan 4 MiB JSON keluaran. Batas JSON berlaku saat serialisasi. libpq dapat menampung hasil yang lebih besar sebelum serialisasi. Batasi baris di SQL. Kesalahan adaptor memakai R315.

## Bukti dan batas pengujian

`make test` menjalankan SQLite nyata, pengecekan statis, kesalahan profil dan koneksi ke port lokal tanpa layanan. Bila driver tersedia, tests/driver_contract.cpp mengganti fungsi C dengan simulasi untuk memeriksa parameter, nilai NULL, Unicode, jumlah baris dan pelepasan hasil.

Pengujian server belum terverifikasi di lingkungan pengembangan ini. Dengan dua server lokal khusus tes dan profil di atas, jalankan `make test-live-db`. Untuk satu server gunakan `python3 tests/live_databases.py postgres` atau `python3 tests/live_databases.py mysql`. Tes membaca parameter lewat SELECT dan membuat tabel sementara yang hilang saat koneksi ditutup.
