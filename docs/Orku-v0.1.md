# Spesifikasi Bahasa Orku

**0.1.0-draft.1 · 28 Desember 2026 · Bahasa Indonesia**  
Status usulan sebelum implementasi · Ekstensi sumber `.ork` · Profil pertama **Core**

## 1. Cara membaca spesifikasi

Orku dirancang agar satu berkas kecil bisa langsung dijalankan, sementara program besar bisa menyatakan tipe, batas modul, dan kegagalan secara eksplisit. Implementasi mandiri harus dapat menjalankan Core tanpa PHP. Bahasa yang dipakai untuk menulis compiler pertama bebas. File template Loom dari framework PHP tidak otomatis menjadi program Orku. Usulan ekstensi template baru adalah `.loom`.

Bab 2–13 dan lampiran A menetapkan Core. Kata **wajib** berarti perilaku yang bisa diuji. Bab 14–16 berisi rancangan perluasan dan strategi implementasi. Compiler yang hanya mendukung Core wajib menolak fitur perluasan yang dikenali tetapi belum didukung. Tidak ada klaim performa atau jaminan bahwa compiler sudah tersedia.

### Baca program pertama

```ork
harga :: 5000
jumlah := 3
total := harga * jumlah

check total {
    >= 20000 => out "Gratis ongkir"
    >= 10000 => out "Ongkir hemat"
    _        => out "Tarif biasa"
}

out "Total Rp{total}"
```

Hasil tepat, termasuk baris baru setelah baris terakhir.

```text
Ongkir hemat
Total Rp15000
```

`::` menetapkan konstanta. `:=` membuat variabel yang bisa berubah. `check` menguji dari atas ke bawah dan berhenti pada kecocokan pertama. Mengubah jumlah menjadi 4 cukup untuk mengubah cabang yang dipilih.

### Urutan keputusan

Jika contoh bertentangan dengan aturan, aturan normatif berlaku. EBNF mengatur bentuk, bab semantik mengatur arti dan batasan statis. Setiap perubahan yang mengubah arti program membutuhkan revisi dokumen, contoh migrasi, dan kasus uji.

## 2. Berkas, token, dan baris

- Sumber wajib UTF-8 valid. Satu BOM awal boleh diabaikan. CRLF dinormalisasi menjadi LF. CR tunggal di luar string ditolak. Spasi dan tab memisahkan token. Indentasi untuk keterbacaan.
- Komentar dimulai dengan `//` di luar string hingga akhir baris. LF tetap diproses. Tidak ada komentar bersarang.
- Nama peka huruf besar dan kecil. Bentuk awal ASCII `[A-Za-z_][A-Za-z0-9_]*`. Nama tunggal `_` khusus cabang terakhir. Teks dan komentar mendukung Unicode. Nama tipe buatan dimulai A–Z. Nama nilai, fungsi, parameter, modul, dan field dimulai a–z atau garis bawah. Konstanta juga boleh diawali huruf besar.
- Pemindai mengambil token terpanjang. Contohnya `::`, `:=`, `->`, `=>`, `|>`, `..`, `==`, `!=`, `<=`, `>=` masing-masing satu token. Tanda minus di depan angka adalah operator.
- Kata kunci Core adalah `use type out ask give when otherwise check times each loop wait stop break next else true false and or not`. Nama `together send unsafe pub` dicadangkan. Nama tipe bawaan, fungsi bawaan, dan modul yang diimpor tidak boleh ditimpa.
- Satu pernyataan per baris logis. LF mengakhiri pernyataan, field, atau lengan check. LF kosong berulang menyatu. `}` dan akhir berkas juga menutup pernyataan terakhir. Titik koma ditolak.
- LF di dalam `()` atau `[]` diabaikan. Di dalam kurung kurawal berlaku pemisah baris kembali. Gunakan pembatas paling dalam. LF setelah operator yang memerlukan ruas kanan, koma, atau titik diabaikan. LF sebelum `|>`, `otherwise`, atau `else` juga diabaikan. Kurung kurawal pembuka harus pada baris header. LF tepat setelah `{` dan sebelum `}` opsional.
- Di header `when` dan `check`, kurung kurawal pertama di tingkat terluar membuka blok. Konstruktor record di posisi ini harus diberi kurung, misalnya `check (Item { id: 1 }).id {`. Di tempat lain, nama tipe diikuti `{` membuka konstruktor. Nama konstanta tidak boleh sama dengan nama tipe.

### Literal

| Jenis | Format | Contoh |
|---|---|---|
| Integer | Satu atau lebih digit desimal, tanpa pemisah | `0`, `007` bernilai tujuh |
| Float | Digit, titik, digit. Tanpa eksponen dalam sumber | `3.14` |
| Boolean | Huruf kecil | `true`, `false` |
| String | Kutip ganda, satu baris fisik | `"Hai {nama}"` |
| Durasi | Integer langsung diikuti unit | `500ms`, `2s` |
| List | Elemen dipisahkan koma | `[3, 4]` |

Titik desimal memerlukan digit di kedua sisi sehingga `1..10` adalah rentang. Angka diikuti langsung nama tanpa unit sah adalah kesalahan leksikal. Escape string yang sah adalah `\\`, `\"`, `\n`, `\r`, `\t`, `{{` dan `}}`. Sepasang kurawal ganda menghasilkan satu kurawal literal. Interpolasi menerima jalur nama seperti `{user.name}` tanpa spasi, panggilan, indeks, atau ekspresi. Hitung dahulu ekspresi kompleks ke variabel lokal. Kurawal tunggal yang tidak berpasangan ditolak.

## 3. Program dan ruang lingkup

Program Core memiliki satu berkas. Urutannya adalah impor, definisi tipe dan fungsi, lalu pernyataan skrip. Tidak ada kewajiban `main()`. Fungsi bernama `main` diperlakukan seperti fungsi biasa dan harus dipanggil eksplisit. Semua nama tipe dan fungsi didaftarkan sebelum pemeriksaan isi sehingga referensi maju sah.

Eksekusi pernyataan dimulai dari atas. Satu blok membuat scope leksikal. Variabel dan konstanta terlihat setelah inisialisasi selesai sampai akhir scope. Deklarasi ulang atau penutupan nama lokal yang masih terlihat ditolak, termasuk nama parameter dan pengikat `each`. Dua cabang sejajar boleh memakai nama lokal sama. Fungsi tidak menangkap variabel atau konstanta skrip. Kirim data lewat parameter. Deklarasi fungsi dan tipe hanya di tingkat berkas.

```ork
PI :: 3.14159
radius: f64 := 2.0
luas := PI * radius * radius
radius = 3.0
out luas
```

Deklarasi selalu membutuhkan nilai. `=` memperbarui target yang sudah ada tanpa mengubah tipenya. Ruas kanan dievaluasi sekali sebelum penulisan. Konstanta bersifat tetap hingga ke semua elemen. Inisialisasinya wajib ekspresi konstan berupa literal, konstanta terdahulu, operator murni, list atau record konstan. Interpolasi, pembacaan input, dan panggilan fungsi dilarang dalam konstanta. Kesalahan evaluasi konstanta menghentikan kompilasi.

## 4. Tipe dan representasi nilai

| Tipe | Aturan |
|---|---|
| `Int`, `i64` | Alias yang sama, integer bertanda 64 bit |
| `i8 i16 i32` | Integer bertanda sesuai lebar, komplemen dua |
| `u8 u16 u32 u64` | Integer tanpa tanda sesuai lebar |
| `Float`, `f64` | Alias yang sama, IEEE 754 binary64 |
| `Bool` | Hanya true atau false |
| `String` | Urutan skalar Unicode, UTF-8 valid dan tidak dapat diubah |
| `Duration` | Jumlah milidetik dari 0 sampai 2^63−1 |
| `[T]` | List homogen panjang dinamis dengan indeks mulai nol |
| `Range` | Dua batas Int inklusif |
| `Unit` | Hasil fungsi tanpa nilai, tidak dapat disimpan |
| `Result[T]` | Hasil internal yang harus ditangani di tempat |
| Record | Tipe nominal berisi field bernama |

Integer tanpa konteks bertipe Int. Literal integer mengikuti tipe integer yang diharapkan dari anotasi, parameter, field, elemen, assignment, atau pasangan operand bertipe pasti. Literal negatif langsung diperiksa sebagai satu nilai agar minimum i64 sah. Di luar jangkauan menghasilkan E201. Tidak ada konversi diam-diam antara tipe numerik berbeda. `2 + 0.5` ditolak. Tulis `2.0 + 0.5`. Tidak ada null, nilai tak terinisialisasi, atau konversi implisit menjadi Bool.

List kosong memerlukan tipe dari konteks. List tak kosong tanpa konteks mengambil tipe elemen pertama. Indeks wajib Int. `len` pada string menghitung skalar Unicode, pada list menghitung elemen. String tidak dapat diindeks dengan angka di Core. Kesetaraan string membandingkan urutan skalar persis tanpa normalisasi.

### Record dan salinan

```ork
type User {
    name String
    age Int
    active Bool
}

a := User {
    name: "Kenzie"
    age: 18
    active: true
}
b := a
b.age = 19
out "{a.age} / {b.age}"
```

Hasil `18 / 19`. Konstruktor wajib mengisi semua field tepat sekali. Urutan evaluasi mengikuti teks. Field tidak dikenal ditolak. Record kosong diizinkan. Siklus definisi tipe, termasuk yang melalui list, ditolak di Core. Nilai record dan list memiliki semantik salinan independen, termasuk saat diteruskan ke fungsi. Implementasi boleh berbagi penyimpanan sampai ditulis jika perilakunya sama. Akses tulis ke field atau elemen harus berakar pada variabel yang dapat diubah. Indeks target dievaluasi sekali dari kiri ke kanan sebelum ruas kanan. Batas indeks diperiksa sebelum akses.

## 5. Ekspresi dan operator

Prioritas menurun dari atas. Tanda kurung dapat mengubah pengelompokan.

| Tingkat | Operator | Asosiasi |
|---|---|---|
| 10 | Panggilan, field, indeks | Kiri |
| 9 | `-` unary, `not` | Kanan |
| 8 | `* / %` | Kiri |
| 7 | `+ -` | Kiri |
| 6 | `..` | Tunggal |
| 5 | `< <= > >=` | Tunggal |
| 4 | `== !=` | Tunggal |
| 3 | `and` | Kiri |
| 2 | `or` | Kiri |
| 1 | `|>` | Kiri |

- Operan dan argumen dievaluasi dari kiri ke kanan. `and` dan `or` berhenti segera setelah hasil pasti. Semua cabang tetap diperiksa secara statis. Perbandingan berantai seperti `a < b < c` ditolak.
- `+ - * /` membutuhkan dua angka bertipe sama. `+` juga menggabungkan dua String. `%` khusus integer. Minus unary untuk integer bertanda atau Float. Pembagian integer memotong menuju nol. Sisa mengikuti tanda pembilang. `-7 / 3` menghasilkan `-2` dan `-7 % 3` menghasilkan `-1`.
- Overflow integer wajib gagal pada semua mode build. Pembagian dan modulo nol gagal, termasuk pembagi float nol. Minimum integer bertanda dibagi −1 gagal overflow, sisanya nol. Float dibulatkan ke terdekat dengan seri ke genap di setiap operasi. Hasil nonfinit gagal. Optimasi dilarang mengubah hasil teramati.
- Operator urutan menerima pasangan angka bertipe sama atau dua Duration. Kesetaraan menerima angka setipe, Bool, String, atau Duration. List, Range, dan record tidak memiliki kesetaraan implisit.
- `..` membutuhkan dua Int. Batas akhir ikut dihitung. Rentang turun kosong. Rentang tidak perlu dialokasikan sebagai list dan iterasi berhenti tepat di batas atas tanpa menambah lagi.
- `x |> f(a)` sama dengan `f(x, a)`. `x |> f` sama dengan `f(x)`. Nilai kiri hanya dihitung sekali. `|> out` khusus tahap terakhir dalam pernyataan mandiri. Hasil Unit dilarang dipakai sebagai nilai.

```ork
double(x: Int) -> x * 2

3 + 4 |> double |> out
```

Hasil `14`. Assignment, deklarasi, dan `else` penanganan kegagalan berada di luar tabel ekspresi biasa.

## 6. Fungsi

```ork
add(a, b) -> a + b

biaya(harga: Int, jumlah: Int): Int -> {
    when jumlah <= 0 {
        give 0
    }
    give harga * jumlah
}

out add(2, 3)
out biaya(5000, 3)
```

`->` memisahkan tanda tangan dan isi. Anotasi hasil opsional ditulis setelah `)` dengan `:`. Satu ekspresi memberikan hasil otomatis. Blok memerlukan `give nilai` pada seluruh jalur yang dapat selesai untuk fungsi bernilai. Fungsi tanpa hasil mengembalikan Unit lewat akhir blok atau `give` tanpa nilai. `give` di luar fungsi ditolak.

- Jumlah argumen tepat, posisi sesuai urutan, parameter hanya baca. Tidak ada overload, argumen default, closure, atau fungsi sebagai nilai di Core.
- Fungsi tanpa anotasi lengkap diperiksa untuk setiap kombinasi tipe argumen aktual yang berbeda. Setiap kombinasi harus menghasilkan satu tipe konsisten. Fungsi semacam ini harus punya setidaknya satu pemanggilan yang menentukan semua tipe parameter. Pemeriksaan nama dan struktur tetap berlaku pada semua definisi.
- Siklus pemanggilan langsung atau tidak langsung mewajibkan anotasi lengkap parameter dan hasil semua anggota siklus. Mengembalikan tipe yang berubah antarjalur ditolak.
- Analisis jalur bersifat struktural. `give` dan `stop` menutup jalur. `when` menutup jika kedua cabang menutup. `check` menutup jika semua lengan menutup. Loop secara konservatif dianggap bisa selesai. Kode setelah jalur tertutup tetap diperiksa.

```ork
faktor(n: Int): Int -> {
    when n <= 1 {
        give 1
    }
    give n * faktor(n - 1)
}

out faktor(5)
```

Keluaran `120`. Tidak ada jaminan optimasi rekursi ekor.

## 7. Kondisi dan pemilihan cabang

```ork
saldo := 15000
harga := 12000

when saldo >= harga {
    saldo = saldo - harga
    out "Sisa {saldo}"
} otherwise {
    out "Saldo tidak cukup"
}
```

`when` memerlukan Bool dan hanya menjalankan satu blok. `otherwise` opsional. Kondisi lanjutan memakai `when` di dalam blok alternatif.

```ork
umur := 18
check umur {
    >= 60 => out "Lansia"
    >= 18 => out "Dewasa"
    >= 13 => out "Remaja"
    _     => out "Anak-anak"
}
```

`check` menghitung subjek sekali. Setiap lengan berisi literal atau konstanta yang bisa dibandingkan dengan subjek. Tanpa operator artinya `==`. Operator eksplisit mengikuti bab 5. Pemilihan berhenti pada kecocokan pertama. Tidak ada eksekusi lanjutan ke lengan berikutnya. Tepat satu `_` wajib di akhir. Setelah `=>` boleh satu pernyataan sederhana atau satu blok. Setiap lengan punya scope sendiri. `check` tidak mengembalikan nilai.

## 8. Iterasi dan waktu

```ork
3 times {
    out "Mulai"
}

total := 0
1..10 each n {
    total = total + n
}
out total

loop {
    total = total - 1
    when total == 50 {
        break
    }
}
```

- `times` menghitung jumlah sekali. Tipe Int, nol melewati blok, negatif gagal R304.
- `each` menerima list atau Range. Nilai koleksi disalin secara semantik sekali saat masuk. Urutan list dari indeks nol. Pengikat iterasi hanya baca dan dibuat baru per iterasi. Mengubah list asal tidak mengubah urutan yang sedang dikunjungi.
- `loop` berulang sampai alur keluar. `break` keluar dari loop terdekat. `next` langsung ke iterasi berikutnya. Keduanya dilarang di luar loop dalam fungsi atau skrip yang sama.
- `wait 500ms` menunda alur saat ini sekurang-kurangnya 500 milidetik menurut jam monotonik. `wait 0s` selesai segera. `1s` sama dengan `1000ms`. Waktu bangun tepat dan penjadwalan real-time tidak dijamin.

## 9. Input, output, dan kegagalan yang bisa ditangani

```ork
nama := ask "Nama? "
umur := ask "Umur? " |> int else {
    out "Gunakan angka bulat"
    stop 1
}

out "Halo {nama}, umur kamu {umur}"
```

`out` menulis satu nilai ke stdout diikuti LF. String ditulis apa adanya, Bool memakai huruf kecil, integer desimal tanpa pemisah, Duration dalam milidetik dengan akhiran ms. Float memakai desimal terpendek yang kembali ke nilai sama, dengan titik dan minimal satu angka pecahan untuk bentuk bulat, tanpa eksponen, nol negatif menjadi `0.0`. Nilai lain tidak bisa dicetak langsung. Interpolasi menggunakan format yang sama.

`ask` menerima literal String yang boleh diinterpolasi. Prompt langsung ditulis dan di-flush tanpa LF. Satu baris dibaca tanpa LF atau CRLF. Baris kosong menghasilkan string kosong. Baris terakhir tanpa LF sah. EOF tanpa data atau UTF-8 masukan rusak menyebabkan R305. Karakter input yang dipantulkan terminal berada di luar stdout program.

`int(teks)` menerima String dan menghasilkan Result[Int]. Format yang diterima persis `[+-]?[0-9]+` dalam rentang Int, tanpa spasi. `else { ... }` menangani kegagalan pada ruas kanan deklarasi atau assignment. Blok penanganan wajib menutup jalur lewat `stop` atau `give`, langsung atau melalui percabangan lengkap. Nama baru belum terlihat di dalamnya. Target assignment lama tidak diperbarui saat gagal. Di Core, Result hanya boleh muncul sebagai hasil akhir ruas kanan tersebut. Jika `else` dihilangkan, kegagalan menjadi R306 dan hasil sukses otomatis dibuka. `else` pada nilai biasa ditolak. `otherwise` khusus kondisi Bool.

`stop` tanpa argumen mengakhiri seluruh program dengan status 0. `stop n` menerima Int dari 0 sampai 125. Nilai lain gagal R307. Akhir skrip normal memberi status 0. Output yang sudah ditulis tetap tersedia.

## 10. Modul dan pustaka Core

Prelude otomatis memuat `len`, `int`, dan tipe bawaan. `out`, `ask`, dan `wait` merupakan bentuk bahasa. Impor harus unik dan muncul sebelum definisi apa pun. Core hanya mengakui modul bawaan berikut. Impor tidak menjalankan efek samping.

| Modul | Operasi | Kontrak |
|---|---|---|
| `use math` | `math.abs(x)` | Int ke Int, minimum Int gagal R302 |
| `use math` | `math.min(a,b)`, `math.max(a,b)` | Dua Int ke Int |
| `use file` | `file.read(path)` | String ke Result[String], baca seluruh berkas UTF-8 |

`file.read` memakai direktori kerja proses untuk jalur relatif, mempertahankan isi termasuk LF, dan gagal jika berkas tidak terbaca atau UTF-8 rusak. Akses mengikuti hak proses host. Nama modul tidak menyuntikkan fungsi global.

```ork
use file

data := file.read("config.json") else {
    out "Konfigurasi tidak tersedia"
    stop 1
}
out len(data)
```

Core tidak mewajibkan parser JSON. Contoh ini menghitung panjang isi teks. Desain API modul lain perlu spesifikasi terpisah.

## 11. Memori, efek, dan portabilitas

Core menerapkan nilai dengan masa hidup otomatis. Tidak ada pointer mentah, referensi yang bisa menggantung, pembebasan manual, atau akses melewati batas. Strategi seperti alokasi stack, penghitung referensi dan salin-saat-tulis boleh digunakan selama efek program sama. Implementasi wajib menjaga nilai hidup selama masih bisa dipakai. Byte order, ukuran pointer, ABI, lokasi alokasi, dan layout record tidak dapat diamati program Core.

Program Core berurutan. Compiler boleh mengoptimalkan operasi murni selama urutan I/O, titik kegagalan, dan hasil tetap sama. Durasi, filesystem dan input berasal dari host. Kehabisan memori atau stack harus dilaporkan sebagai kegagalan sumber daya jika host masih memungkinkan. Kapasitas minimum sumber daya belum ditetapkan.

## 12. Diagnostik dan proses

Seluruh sumber diperiksa sebelum efek program pertama. Kesalahan statis menghentikan kompilasi dengan status 2 dan stdout kosong. Kegagalan runtime tak tertangani memakai status 1 dengan diagnostik di stderr. `stop 1` sendiri tidak mencetak diagnostik. Urutan prioritas pemeriksaan adalah token, grammar, nama dan scope, tipe dan alur, evaluasi konstanta. Bila ada banyak kesalahan pada fase sama, laporkan lokasi awal terlebih dahulu. Diagnostik tambahan boleh diberikan.

| Kode | Arti |
|---|---|
| E001 | UTF-8, token, unit, escape atau string tidak sah |
| E010 | Bentuk grammar, penutup, pemisah atau wildcard salah |
| E020 | Fitur cadangan belum didukung |
| E101 | Nama atau modul tidak ditemukan |
| E102 | Nama duplikat, tertutup atau terlarang |
| E103 | Target hanya baca atau tidak bisa ditulis |
| E104 | Kontrol alur di luar tempatnya |
| E200 | Tipe, operasi, field, atau argumen tidak cocok |
| E201 | Literal di luar rentang |
| E202 | Tipe tidak dapat disimpulkan atau tipe siklik |
| E203 | Hasil fungsi atau penanganan gagal tidak lengkap |
| E204 | Inisialisasi konstanta tidak sah atau evaluasinya gagal |
| R301 | Pembagi nol |
| R302 | Overflow atau float nonfinit |
| R303 | Indeks di luar batas |
| R304 | Jumlah pengulangan negatif |
| R305 | Input atau output standar gagal |
| R306 | Result gagal tanpa penanganan |
| R307 | Status stop di luar rentang |

Format minimum memuat kode, nama berkas, baris, kolom, dan pesan. Nomor mulai satu, kolom menghitung skalar Unicode dan tab dihitung satu. Tunjuk awal token bermasalah. Pada nama yang hilang tunjuk nama tersebut, pada kegagalan aritmetika tunjuk operator. Teks pesan dapat diterjemahkan tanpa mengganti kode.

```text
E101  main.ork:2:5
out hagra
    ^^^^^
Nama 'hagra' belum dikenal. Mungkin maksudmu 'harga'?
```

## 13. Konformitas

Berkas pendamping `Orku-cases-v0.1.json` merupakan data uji rancangan. Setiap entri memuat sumber, stdin, stdout yang diharapkan, status keluar dan kode diagnostik utama atau null. Gunakan direktori kerja kosong per kasus kecuali jika ada pemetaan files. Bandingkan UTF-8 persis termasuk LF. Jalankan ulang pada interpreter dan executable native ketika keduanya tersedia. Lulus seluruh contoh merupakan syarat minimum. Implementasi tetap wajib memenuhi aturan yang belum tercakup data uji.

## 14. Perluasan yang direncanakan

Contoh di bab ini menggambarkan arah desain. Sintaks dan perilakunya belum masuk klaim kompatibilitas Core.

### Koleksi dan pipeline

```ork
users
    |> filter(.active)
    |> sort(.age)
    |> take(10)
    |> out
```

Usulan `.active` adalah proyeksi field pada elemen. Filter memerlukan Bool. Sort stabil menaik. Take tidak melebihi panjang list. Sebelum dibakukan, tentukan bentuk fungsi sebagai nilai, tipe generik, dan format cetak koleksi. Dalam Core, gunakan `each` dan cetak satu field per item.

### Concurrency terstruktur

```ork
together {
    loadProducts()
    loadCategories()
}
```

Usulan setiap baris menjadi tugas independen. Blok menunggu semua tugas. Urutan selesai bebas. Larang berbagi nilai yang bisa ditulis tanpa sinkronisasi. Tentukan pembatalan, urutan pelaporan kegagalan, transfer kepemilikan, dan model memori sebelum fitur diterima. Pekerjaan saling bergantung tetap berurutan.

### Web dan AI

```ork
use web

app := web.server(8080)
app.get("/") -> {
    send "Halo Orku"
}
app.start()
```

```ork
use ai

model := ai.network {
    input 784
    dense 128
    relu
    output 10
}
```

Rute memerlukan callback dan kontrak respons. Blok model memerlukan aturan builder, dimensi tensor, dtype, perangkat dan pelaporan kegagalan. Prioritaskan API pustaka dengan mekanisme blok yang sama. Jangan menambah kata kunci global untuk tiap operasi library.

### Sistem, robotika, dan perangkat keras

| Profil usulan | Kebutuhan sebelum dibakukan |
|---|---|
| Hosted | Library OS, proses, jaringan, akses berkas, waktu |
| Freestanding | Titik masuk eksplisit, linker, alokasi opsional, penanganan panic tanpa OS |
| Embedded | I/O volatil, interrupt, batas stack, aturan waktu, target perangkat |
| GPU | Ruang alamat, sinkronisasi, transfer memori, kemampuan backend |

Rancangan kontrol manual perlu membedakan pemilik, pinjaman, dan pointer mentah. Akses mentah dibatasi dalam `unsafe` dengan kewajiban validitas dan alignment. Jangan membuka `free` pada nilai otomatis. Interoperabilitas C memerlukan representasi layout eksplisit. Compiler harus menolak library yang membutuhkan fasilitas host yang tidak tersedia. Dukungan keamanan defensif dapat dimulai dari pemrosesan log, pemeriksaan integritas, dan antarmuka pustaka keamanan yang teruji.

## 15. Tooling dan kompatibilitas

Kontrak CLI yang diusulkan memakai `orku check main.ork` untuk pemeriksaan statis, `orku run main.ork` untuk menjalankan program dan `orku build main.ork` untuk menghasilkan executable. Mode check tidak boleh mengeksekusi program. Format sumber standar menggunakan empat spasi, satu spasi di kedua sisi operator biner, dan LF akhir. Formatter tidak boleh mengubah makna program.

Rencana modul multi-file memakai `orku.toml` untuk edisi bahasa, nama paket, dan dependensi. `orku.lock` merekam resolusi persis. Aturan ekspor, versi paket, siklus impor dan penerbitan perlu rancangan tersendiri. Edisi bahasa dan versi compiler harus dicatat terpisah. Selama draft, perubahan kompatibilitas dicatat dalam riwayat revisi.

## 16. Tahapan implementasi setelah persetujuan

| Tahap | Implementasi | Kriteria selesai |
|---|---|---|
| M0 | Token dan rentang sumber | Bedakan desimal, rentang, komentar dan string. Lokasi kesalahan konsisten |
| M1 | Parser, AST, evaluator kecil | Deklarasi, integer, prioritas, out, dan kesalahan nama bekerja |
| M2 | Scope, tipe, fungsi dan kontrol alur | Cabang tak terpilih diperiksa tanpa dieksekusi. Rekursi bertipe berjalan |
| M3 | Record, list, modul dan I/O | Semantik salinan, batas, interpolasi, file dan Result sesuai Core |
| M4 | Backend native | Output dan kegagalan cocok dengan evaluator, termasuk pada optimasi |
| M5 | Perluasan terpilih | Setiap fitur mempunyai grammar, kontrak, kasus positif dan negatif |

Target kerja pertama adalah `out 2 + 3 * 4` menghasilkan `14` diikuti LF. Pemilihan Rust untuk bootstrap, parser Pratt, IR, LLVM atau backend lain merupakan keputusan implementasi. Spesifikasi tidak mengunci teknologi itu. Tidak ada target kecepatan yang dianggap tercapai tanpa pengukuran.

## Lampiran A · Grammar EBNF Core

Tanda kutip menandai terminal. Kurung siku berarti opsional, kurawal berarti pengulangan nol atau lebih, garis vertikal berarti pilihan. Setiap produksi berakhir dengan titik. Terminal leksikal ID, TYPEID, INT, FLOAT, DURATION, STRING, NL dan EOF mengikuti bab 2. ID mencakup nama tipe secara leksikal. TYPEID adalah nama tipe dengan aturan kapitalisasi atau tipe bawaan. Peran nama dibatasi bab 2–4. Pemindai mengabaikan NL awal dan akhir file, serta NL tepat di sisi dalam pembuka dan penutup blok. Untuk produksi file, tambahkan satu NL sintetis setelah token terakhir berkas tidak kosong. Tidak ada NL sintetis di dalam blok.

```ebnf
file       = { import NL } { definition NL } { statement NL } EOF .
import     = "use" ID .
definition = recordDef | function .
recordDef  = "type" TYPEID "{" [ fieldDef { NL fieldDef } ] "}" .
fieldDef   = ID typeRef .
typeRef    = TYPEID | "[" typeRef "]" .
function   = ID "(" [ param { "," param } ] ")" [ ":" typeRef ]
             "->" ( block | expr ) .
param      = ID [ ":" typeRef ] .
block      = "{" [ statement { NL statement } ] "}" .
statement  = simple | branch | select | repeat | "loop" block .
simple     = declare | constant | assign | "out" expr | "wait" expr
           | "give" [ expr ] | "stop" [ expr ] | "break" | "next"
           | expr [ "|>" "out" ] .
declare    = ID [ ":" typeRef ] ":=" rhs .
constant   = ID [ ":" typeRef ] "::" expr .
assign     = target "=" rhs .
target     = ID { "." ID | "[" expr "]" } .
rhs        = expr [ "else" block ] .
branch     = "when" expr block [ "otherwise" block ] .
select     = "check" expr "{" { arm NL } "_" "=>" action "}" .
arm        = [ relation ] pattern "=>" action .
pattern    = [ "-" ] ( INT | FLOAT ) | DURATION | STRING
           | "true" | "false" | ID .
relation   = "==" | "!=" | "<" | "<=" | ">" | ">=" .
action     = simple | block .
repeat     = expr ( "times" | "each" ID ) block .
expr       = disj { "|>" stage } .
stage      = path [ args ] .
disj       = conj { "or" conj } .
conj       = equal { "and" equal } .
equal      = ordering [ ( "==" | "!=" ) ordering ] .
ordering   = range [ ( "<" | "<=" | ">" | ">=" ) range ] .
range      = sum [ ".." sum ] .
sum        = product { ( "+" | "-" ) product } .
product    = unary { ( "*" | "/" | "%" ) unary } .
unary      = ( "-" | "not" ) unary | postfix .
postfix    = atom { "." ID | "[" expr "]" | args } .
atom       = INT | FLOAT | DURATION | STRING | "true" | "false"
           | "ask" STRING | construct | ID | list | "(" expr ")" .
path       = ID { "." ID } .
args       = "(" [ expr { "," expr } ] ")" .
list       = "[" [ expr { "," expr } ] "]" .
construct  = TYPEID "{" [ field { NL field } ] "}" .
field      = ID ":" expr .
```

### Aturan pemilihan produksi

1. Di tingkat file, jika setelah pasangan kurung parameter ada `->` atau anotasi hasil diikuti `->`, baca definisi fungsi. Panggilan biasa tidak membuka definisi.
2. Untuk awalan ID, periksa deklarasi, konstanta dan target assignment sebelum ekspresi. Setelah ekspresi lihat `times` atau `each` sebelum menerima pernyataan mandiri. Ekspresi mandiri wajib berupa panggilan, pipeline berakhir panggilan, atau pipeline menuju out. Hasil Result tidak boleh dibuang.
3. `|> out` tidak dimakan oleh stage karena out kata kunci. Panggilan hanya sah untuk fungsi bernama, prelude atau fungsi modul yang diimpor. Akses field lewat titik pada nilai memerlukan record.
4. STRING pada pattern harus tanpa interpolasi. ID pada pattern wajib konstanta. Tipe Unit hanya untuk anotasi hasil fungsi. Result tidak boleh dieja sebagai anotasi pengguna. Koma penutup setelah elemen terakhir tidak diizinkan.
5. Tanda `{` setelah tipe hanya membuka konstruktor sesuai batasan header bab 2. Tipe dan konstanta dapat dibedakan melalui daftar nama yang dideklarasikan. Blok bukan ekspresi.

## Lampiran B · Keputusan yang perlu ditinjau sebelum edisi stabil

- Apakah inferensi per kombinasi argumen tetap diizinkan untuk fungsi yang diekspor lintas paket?
- Apakah kegagalan konversi wajib ditangani secara eksplisit pada edisi selanjutnya?
- Apakah nama Unicode perlu didukung sejak versi pertama yang dirilis?
- Bagaimana membatasi biaya salinan list ketika penggunaan memori harus dapat diprediksi?
- Apakah profil awal native cukup untuk Linux x86-64 sebelum pengembangan lintas target?

Selama belum direvisi, keputusan Core dalam bab 2–13 berlaku untuk implementasi acuan.
