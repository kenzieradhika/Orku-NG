# 01 · Mulai dari checkout bersih

**Tujuan** Pastikan kamu mengerjakan versi Orku yang dimaksud sebelum menyentuh kode. Panduan ini mengikuti `main` alpha.11-native di Linux x86-64. Semua perintah dijalankan dari root repo kecuali jika disebutkan lain.

## Kenali jalur yang aktif

Baca [AGENTS.md](../AGENTS.md), [aturan proyek](../orku.md), lalu [Makefile](../Makefile). Cari daftar `COMPILER` dan `RUNTIME`. Setiap nama di kedua daftar itu ikut menentukan hasil build. File baru yang hanya tersimpan di disk belum tentu dikompilasi.

```sh
git fetch origin --prune
git status --short
git log -5 --oneline --decorate
git rev-parse HEAD origin/main
uname -sm
```

Jika ada pekerjaan orang lain, jangan lakukan reset atau clean. Buat worktree dari basis yang disepakati. Untuk pekerjaan di main, contoh nama branch di bawah dapat disesuaikan dengan tugas.

```sh
git worktree add -b belajar/orku ../orku-lab origin/main
cd ../orku-lab
make
./orku --version
./orku doctor
./orku run examples/hello.ork
```

Harapkan `Halo dari Orku!`. Awalan `./` memastikan yang dipanggil adalah CLI lokal. Jika shell menampilkan `Exec format error`, cocokkan arsitektur mesin dengan seed. Jangan mengubah checksum untuk meloloskan build.

## Percobaan pertama

Simpan sebagai `build/latihan.ork`. Direktori `build` sudah dibuat oleh Make.

```ork
nama := "Orku"
out "Halo, {nama}!"
```

```sh
./orku check build/latihan.ork
./orku run build/latihan.ork
./orku build build/latihan.ork -o build/latihan
./build/latihan
```

`check` sukses tidak mencetak apa pun. Dua cara eksekusi harus mencetak `Halo, Orku!`. Jika hanya salah satunya berhasil, catat direktori kerja, argv, stdin, stderr dan exit status keduanya. Simpan program terkecil yang memicu beda hasil.

**Cek pemahaman** Di mana compiler untuk program biasa? Ikuti `main` dalam [compiler.ork](../selfhost/compiler.ork) ke `compile` lalu `coreRoot`. Jika checkout berisi `bootstrap/compiler` dan target `selfhost`, baca bab 10 sebelum meneruskan.

---

[Indeks](../README.md#belajar-orku) · [Menulis program Core](02-core.md)
