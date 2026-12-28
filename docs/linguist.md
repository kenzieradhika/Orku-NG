# Orku dan statistik bahasa GitHub

GitHub memakai [Linguist](https://github.com/github-linguist/linguist) pada branch default. Saat diperiksa pada 28 Desember 2026, [daftar bahasa](https://github.com/github-linguist/linguist/blob/main/lib/linguist/languages.yml) belum memuat Orku atau ekstensi .ork. Grammar VS Code hanya berlaku di editor.

Linguist [menganggap examples/ sebagai dokumentasi](https://github.com/github-linguist/linguist/blob/main/lib/linguist/documentation.yml). Aturan di [.gitattributes](../.gitattributes) mencabut pengecualian dokumentasi untuk program examples/**/*.ork. Deteksi bahasa tetap otomatis. Statistik baru dapat mengenali Orku setelah dukungan tersedia di GitHub.

## Bahan pengajuan

- [Grammar TextMate](../editors/vscode/orku.tmLanguage.json) memakai scope source.orku dengan [penanda lisensi](../editors/vscode/orku.tmLanguage.json.license).
- [Source stats](../tools/source_stats.ork) membaca file UTF-8 dan menghitung baris kode, komentar dan baris kosong. Jalankan `printf 'examples/kasir.ork\n' | ./orku run tools/source_stats.ork` setelah make. Baris dengan komentar setelah kode dihitung sebagai kode.
- [MIT](../LICENSES/MIT.txt) hanya berlaku pada dua berkas tersebut. Cakupan ini tidak mencakup compiler, runtime, kode ekstensi JavaScript atau contoh lain.
- `make test` memeriksa metadata grammar, beberapa pola regex dan kesamaan hasil utilitas di interpreter dan executable native. Uji integrasi Linguist dilakukan terpisah.

Usulan entri untuk lib/linguist/languages.yml di repo Linguist:

```yaml
Orku:
  type: programming
  color: "#7C3AED"
  extensions:
    - ".ork"
  tm_scope: source.orku
  ace_mode: text
```

## Syarat sebelum pengajuan

1. Periksa [panduan kontribusi terbaru](https://github.com/github-linguist/linguist/blob/main/CONTRIBUTING.md). Saat pemeriksaan, ekstensi yang lazim muncul berkali-kali per repo membutuhkan setidaknya 2.000 file terindeks dalam setahun terakhir di repo publik non-fork, dengan sebaran wajar di berbagai pemilik dan repo.
2. Tinjau [hasil pencarian .ork](https://github.com/search?type=code&q=NOT+is%3Afork+path%3A*.ork) dan [hasil di luar akun pengembang](https://github.com/search?type=code&q=NOT+is%3Afork+path%3A*.ork+NOT+user%3Akenzieradhika). Periksa isi sampel secara manual. Ekstensi yang sama dipakai proyek lain, misalnya [Ork](https://github.com/graue/esofiles/tree/master/ork). Jumlah seluruh hasil tidak membuktikan adopsi Orku.
3. Setelah bukti cukup, uji impor grammar dengan script/add-grammar dari checkout Linguist. Jika perlu, sediakan repo grammar khusus dengan salinan pemberitahuan MIT. Periksa konflik ekstensi lagi dan sertakan contoh penggunaan nyata beserta sumber dan lisensinya.
4. Jalankan script/update-ids dan bundle exec rake test di checkout Linguist. Lengkapi template PR upstream dengan bukti penggunaan, hasil pengujian dan informasi lisensi. Keputusan penerimaan berada pada maintainer Linguist.
