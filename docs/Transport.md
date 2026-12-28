# HTTPS, token dan WebSocket lokal

Fitur alpha.8 ini berjalan dengan `orku run` di Linux x86-64 pada 127.0.0.1. Server menangani satu koneksi pada satu waktu, termasuk selama sesi WebSocket berlangsung. Gunakan untuk pengembangan lokal. Endpoint ini belum memiliki pengelolaan akun, rotasi otomatis, distribusi sesi, atau pembatasan laju.

## Mencoba contoh

Jalankan `make` dari root repo. Compiler CLI menggunakan OpenSSL 3 dan `pkg-config --static --libs openssl` untuk menemukan pustaka tambahan. Tes menggunakan Python 3 dan executable `openssl`. Pada Debian 13, siapkan `build-essential`, `pkg-config`, `libssl-dev`, `zlib1g-dev`, `libzstd-dev`, `openssl`, `libsqlite3-0`, dan `python3`.

Lihat [secure_api.ork](../examples/secure_api.ork). Dengan Bash, contoh berikut membuat kunci dan sertifikat percobaan di direktori sementara, lalu mengirim permintaan ke rute status. Token bersifat acak dan tidak perlu ditempelkan ke sumber Orku. Gunakan direktori ini hanya untuk uji lokal, simpan kunci di luar Git.

```sh
repo="$PWD"
demo=$(mktemp -d)
(
    set -eu
    cd "$demo"
    umask 077
    openssl req -x509 -newkey rsa:2048 -nodes -days 1 \
        -subj /CN=localhost -addext subjectAltName=DNS:localhost \
        -keyout key.pem -out cert.pem
    export ORKU_API_TOKEN="$(openssl rand -hex 32)"
    "$repo/orku" run "$repo/examples/secure_api.ork" &
    pid=$!
    printf 'Authorization: Bearer %s\n' "$ORKU_API_TOKEN" |
        curl --noproxy '*' --retry 2 --retry-connrefused --cacert cert.pem \
        --header @- https://localhost:8443/status
    wait "$pid"
)
```

Respons berisi `Orku siap`. Server otomatis berhenti setelah lima detik tanpa koneksi baru atau 100 koneksi. Hapus kunci dan sertifikat sementara setelah selesai. Untuk uji otomatis yang membersihkan direktorinya sendiri, gunakan `python3 tests/transport.py`.

## Kontrak API

- `web.https(port, batas, rantaiPEM, kunciPEM)` memakai aturan rute [web](Web.md). Server menerima TLS 1.2 dan yang lebih baru. Kunci privat PEM tidak memakai kata sandi interaktif. Kesalahan inisialisasi TLS menghasilkan R313. Server tidak beralih ke HTTP bila TLS gagal. Koneksi dengan handshake gagal tetap dihitung terhadap batas.
- `web.requireBearer("ORKU_API_TOKEN")` menerima **nama** variabel lingkungan. Panggil di tingkat program sebelum membuka server. Semua rute, termasuk upgrade WebSocket, memerlukan header `Authorization: Bearer <token>` sebelum middleware aplikasi dijalankan. Token yang diterima terdiri dari 32–1024 karakter ASCII berupa huruf, angka, atau `-._~+/=`. Token hilang atau salah menghasilkan 401 dengan challenge Bearer. Konfigurasi tanpa token, token yang tidak sah, atau pemanggilan `web.serve` setelah mengaktifkan bearer menghasilkan R314. Mulai ulang proses untuk mengganti token.
- `web.socket("/pesan/:ruang", pesan)` menerima callback dua String dengan hasil String. Callback menerima satu pesan teks utuh dan parameter jalur. Hasilnya dikirim sebagai satu pesan teks. Filter `web.before` berlaku pada permintaan awal, sebelum upgrade. Klien dengan Origin harus memakai skema dan port yang sama dengan server, dengan host localhost atau 127.0.0.1. Klien tanpa Origin juga diterima. Untuk rute dengan bearer, gunakan klien yang dapat memasang header Authorization.
- `web.socket` dengan `web.serve` menggunakan WS. Dengan `web.https`, koneksinya memakai WSS. Contoh memakai `wss://localhost:8443/pesan/utama`. Pesan `halo` menghasilkan balasan `utama: halo`.

## Batas dan pengujian

Pesan UTF-8 maksimal 1 MiB termasuk seluruh fragmen. Server menangani ping, pong, dan close. Frame biner, kompresi, broadcast dan negosiasi subprotokol belum tersedia. Per sesi ada batas 256 frame, tenggat I/O 5 detik per frame dan 60 detik untuk sesi. Batas I/O tidak menghentikan callback Orku yang terus bekerja. Program masih bisa berhenti melalui `stop`.

Pengujian mencakup autentikasi sebelum upgrade, penolakan origin asing, sertifikat uji, payload terfragmentasi, pesan 66.000 byte, dan kode penutupan untuk frame tidak sah, data biner, UTF-8 rusak serta pesan terlalu panjang. Tes memverifikasi server masih menerima permintaan setelah terjadi error.

Referensi implementasi tersedia di [RFC 6455](https://www.rfc-editor.org/rfc/rfc6455.html), [RFC 6750](https://www.rfc-editor.org/rfc/rfc6750.html), dan [dokumentasi OpenSSL](https://docs.openssl.org/3.5/man3/SSL_get_error/).
