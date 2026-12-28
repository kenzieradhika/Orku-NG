# 09 · Web dan database

**Tujuan** Bedakan pemetaan data, operasi database dan transport jaringan. Uji setiap lapisan sendiri sebelum menghubungkannya.

## Mulai dari data lokal

```ork
use json
struct Menu { nama String }
model := Menu { nama: "" }
hasil := json.decode("{{\"nama\":\"Teh\"}}", model)
out present(hasil)
out valueOr(hasil, model).nama
```

Harapkan `true` dan `Teh`. Kurawal ganda menghasilkan kurawal literal. Ubah nilai JSON menjadi angka 42. `present` harus menghasilkan `false`, lalu fallback menghasilkan baris kosong. Periksa `jsonNode` dan `matchModel` di [json.ork](../selfhost/json.ork) untuk membedakan JSON rusak dan tipe field salah.

## Tambahkan SQLite

Simpan sebagai `build/data.ork`.

```ork
use sqlite
db := "latihan.db"
sqlite.migrate(db, "001", ["CREATE TABLE produk (id INTEGER PRIMARY KEY, nama TEXT NOT NULL)"])
out sqlite.exec(db, "INSERT INTO produk(nama) VALUES (?)", ["Teh"])
out sqlite.query(db, "SELECT nama FROM produk WHERE id=?", [1])
```

Bangun dari root lalu jalankan di direktori sementara baru agar database tidak tercampur dengan data pengguna.

```sh
./orku build build/data.ork -o build/data
exe="$PWD/build/data"
tmp=$(mktemp -d)
(cd "$tmp" && "$exe")
```

Harapkan `1` dan `[{"nama":"Teh"}]`. Migrasi yang sama dapat dikenali lagi, sedangkan INSERT tetap dijalankan setiap kali. Jangan menyusun query dengan interpolasi masukan pengguna. Gunakan parameter dan periksa tipe. Lihat `sqlBind` dan `sqlMigrate` di [sqlite.ork](../selfhost/sqlite.ork).

## Sambungkan ke web

Baca [menu_api.ork](../examples/menu_api.ork) mulai dari `web.route` di bagian bawah. Ikuti POST ke `izin`, `simpan`, `json.decode`, dan `sqlite.insert`. Pada media salah, harapkan 415. Pada harga negatif, harapkan 422. Data valid menghasilkan 201. Cek persistensi dengan GET setelah proses dimulai ulang.

```sh
python3 tests/web.py
ORKU_STANDALONE=1 python3 tests/web.py
python3 tests/transport.py
python3 tests/databases.py
```

`web` memakai proses anak per koneksi. Jangan menyimpan data antarpermintaan hanya di variabel handler. Gunakan database sementara. [transport.ork](../selfhost/transport.ork) memanggil OpenSSL melalui ABI sistem. Pertahankan verifikasi sertifikat, batas frame, dan larangan Bearer lewat HTTP biasa.

**Bukti sebelum merge** Untuk perubahan driver, jalankan `make test-live-db` pada PostgreSQL dan MariaDB sementara atau periksa langkah yang sesuai di [CI](../.github/workflows/native.yml). Catat hasil koneksi dan query secara terpisah. Jangan menyalin kredensial atau kunci ke laporan.

---

[Proyek dan alat pengembang](08-proyek.md) · [Indeks](../README.md#belajar-orku) · [Bootstrap dan serah terima](10-bootstrap.md)
