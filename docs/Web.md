# API lokal, JSON dan SQLite

Fitur ini tersedia melalui `orku run` di Linux x86-64. Jalankan contoh dengan data percobaan. Contoh menu hanya mendengarkan 127.0.0.1, tanpa autentikasi, dan melayani satu koneksi pada satu waktu. Lihat [HTTPS, token dan WebSocket](Transport.md) untuk mengaktifkan fitur jaringan tambahan. Proses lain di mesin yang sama dapat mengubah isi database melalui API.

## Mencoba API menu

Bangun CLI dengan `make`. Dari root repo, jalankan perintah berikut di terminal pertama. Direktori sementara memisahkan `menu.db` dari berkas proyek.

```sh
repo="$PWD"
demo=$(mktemp -d)
echo "$demo"
(cd "$demo" && "$repo/orku" run "$repo/examples/menu_api.ork")
```

Di terminal lain, jalankan contoh klien berikut. Server berhenti setelah 5 detik tanpa koneksi baru atau setelah 100 koneksi. Untuk melanjutkan dengan data yang sama, jalankan kembali baris terakhir di terminal pertama.

```sh
url=http://127.0.0.1:8080/menu
curl -i -H 'Content-Type: application/json' -d '{"nama":"Kopi","harga":12500}' "$url"
curl -i "$url"
curl -i "$url/1"
curl -i -X PUT -H 'Content-Type: application/json' -d '{"nama":"Wedang","harga":8500}' "$url/1"
curl -i -X DELETE "$url/1"
curl -i "$url/1"
```

Di database kosong, respons pertama berstatus 201 dengan ID 1. Gunakan ID dari respons jika database sudah berisi data. Penghapusan sukses menghasilkan 204. Pembacaan berikutnya menghasilkan 404. Daftar menampilkan maksimal 100 baris. Contoh memeriksa nama, harga dan tipe media sebelum menulis.

## Modul web

```ork
use web

sapa(body: String, nama: String): String -> {
    give "Halo {nama}"
}

web.route("GET", "/halo/:nama", sapa)
out web.serve(8080, 10)
```

- `web.route(metode, jalur, fungsi)` menerima GET, POST, PUT, PATCH, DELETE. Fungsi menerima dua String berupa isi permintaan dan nilai satu parameter jalur terakhir. Jalur statis didahulukan. Parameter tetap dalam bentuk URL mentah. Query string diabaikan.
- `web.before(fungsi)` mendaftarkan pemeriksaan berurutan dengan masukan metode dan jalur. Hasil Bool false menghentikan permintaan dengan 403 atau kode yang dipilih melalui `web.status`. Daftarkan pemeriksaan dan rute di tingkat program.
- `web.serve(port, batas)` mengembalikan jumlah koneksi yang diterima. Port 1–65535, batas 1–1000000. Header maksimal 8 KiB, isi permintaan dan respons maksimal 1 MiB, UTF-8. Koneksi ditutup setelah satu permintaan. POST, PUT, PATCH perlu Content-Length. Tidak ada transfer chunked atau keep-alive. Untuk TLS gunakan web.https. Tenggat I/O per koneksi 5 detik. Waktu eksekusi fungsi Orku tidak dibatasi.
- `web.header(nama)` mencari header tanpa membedakan kapitalisasi. Header yang tidak ada menghasilkan string kosong. `web.status(kode)` mengubah status respons aktif. Error runtime yang tidak ditangkap dalam fungsi menghasilkan respons generik 500. `stop` mengakhiri program.
- `web.json(nilai)` mengembalikan JSON dan menetapkan tipe respons JSON. `web.render("<p>[[nama]]</p>", record)` menyisipkan field skalar dengan escaping HTML. Gunakan untuk teks di dalam elemen HTML, hindari konteks JavaScript, CSS dan URL.

## JSON bertipe

`json.encode(nilai)` menangani record, list, Option, enum, Bool, String, Int beserta lebar tetap, dan Float. Enum ditulis sebagai string bernama lengkap. Option kosong menjadi null. Duration, Range, dan Unit belum didukung.

`json.decode(teks, contoh)` menghasilkan `Option[T]`. Argumen kedua dievaluasi untuk menentukan tipe T. JSON rusak, field asing atau duplikat, nilai di luar rentang, dan tipe yang tidak cocok menghasilkan none. Field Option boleh tidak ada. Gunakan `present` untuk membedakan kegagalan dari data kosong dan `valueOr` untuk mengambil nilai. Batas kedalaman 128.

## SQLite

Gunakan `use sqlite`. CLI memuat `libsqlite3.so.0` saat operasi pertama. Di Debian, paket runtime bernama `libsqlite3-0`. Linker dapat memberikan peringatan tentang dlopen dan glibc saat membangun CLI statis. Jalankan modul SQLite dengan pustaka sistem yang kompatibel dengan glibc build. Program ELF Core tidak memerlukan driver ini.

Setiap operasi membuka satu koneksi berbasis berkas, mengaktifkan foreign keys, dan menunggu kunci hingga 2 detik. Jalur relatif mengikuti direktori kerja. Tidak ada sesi :memory: lintas panggilan. Error database dapat ditangkap sebagai R311.

| Operasi | Hasil |
|---|---|
| `sqlite.migrate(db, nama, daftarSQL)` | Bool, true ketika diterapkan. Nama dengan isi sama dilewati, perubahan pada migrasi lama ditolak. Semua perintah berada di satu transaksi |
| `sqlite.exec(db, sql, params)` | Jumlah baris yang berubah |
| `sqlite.query(db, sql, params)` | String JSON berisi daftar baris. Hanya pernyataan baca |
| `sqlite.all(db, tabel)` | String JSON semua baris |
| `sqlite.insert(db, tabel, record)` | rowid terakhir |
| `sqlite.rows(db, tabel, model)` | List record dengan kolom sesuai model, diurutkan berdasarkan id |
| `sqlite.find(db, tabel, id, model)` | Option record |
| `sqlite.update(db, tabel, id, record)` | Jumlah baris berubah. Field id dilewati |
| `sqlite.delete(db, tabel, id)` | Jumlah baris dihapus |

Gunakan tabel dengan primary key integer bernama `id` untuk pemetaan record. Sesuaikan tipe dengan penyimpanan SQLite. Bool tersimpan sebagai integer 0 atau 1. Gunakan field Int untuk membacanya. Hasil query maksimal 4 MiB. Gunakan alias kolom unik dan batasi jumlah baris. BLOB belum didukung.

Argumen params boleh dihilangkan bila tidak ada parameter. Gunakan satu pernyataan SQL tepercaya dan placeholder `?` dengan list nilai sejenis, misalnya `sqlite.query("menu.db", "SELECT nama FROM menu WHERE harga < ?", [15000])`. Jangan menyisipkan masukan HTTP ke teks SQL. Riwayat migrasi disimpan dalam tabel `_orku_migrations`.

## Pengujian

`python3 tests/web.py` menjalankan server dengan port sementara, memeriksa data melalui SQLite dari Python, memulai ulang server, menguji penolakan data salah, memeriksa rollback migrasi, dan menguji batas protokol. `orku check` tidak membuka database atau memulai server. Kompilasi fitur hosted dengan `build` dan `ir` menghasilkan E020.

Lihat [relasi SQLite dan adaptor SQL](Databases.md) untuk memuat record terkait dan mencoba profil PostgreSQL atau MySQL lokal.
