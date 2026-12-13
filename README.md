# Kalkulator Pengenceran

Aplikasi untuk menghitung rumus pengenceran **M₁V₁ = M₂V₂**, tersedia dalam dua versi:

| Versi | File | Cara pakai |
|-------|------|------------|
| Web (HTML) | `kalkulator-pengenceran.html` | Buka langsung di browser, tanpa install apa pun |
| C++ konsol | `kalkulator-pengenceran.cpp` | Kompilasi dengan `g++ -std=c++17`, lalu jalankan |
| Penjalang Windows | `jalankan-pengenceran.bat` | Klik dua kali untuk kompilasi + jalankan otomatis (butuh `g++` di PATH) |

## Fitur

- Menyelesaikan salah satu variabel: **M₁, V₁, M₂, atau V₂**
- Konversi satuan:
  - Konsentrasi: `M`, `mM`, `µM`, `nM`, `ppm`, `mg/L`, `%`
  - Volume/massa: `mL`, `L`, `µL`, `g` (dengan pengaturan kerapatan g/mL)
- Langkah substitusi rumus dan faktor pengenceran
- Modul **Penambahan Pelarut** (menghitung massa akhir dan jumlah air/pelarut yang ditambahkan)
- Opsi **Ambil dari kalkulator utama** secara manual
- Riwayat perhitungan (maks. 10) yang bisa dipakai lagi
- Jumlah desimal hasil bisa diatur (0–8) dan tersimpan

## Menjalankan versi web

Klik dua kali `kalkulator-pengenceran.html` atau buka dengan browser apa pun.

## Menjalankan versi C++

### Otomatis (Windows)
1. Pasang MinGW-w64 dari <https://winlibs.com/> dan tambahkan folder `bin`-nya ke PATH.
2. Klik dua kali `jalankan-pengenceran.bat`.

### Manual
```bash
g++ -std=c++17 -O2 -o pengenceran.exe kalkulator-pengenceran.cpp
pengenceran.exe
```

Di Linux/macOS:
```bash
g++ -std=c++17 -O2 -o pengenceran kalkulator-pengenceran.cpp
./pengenceran
```

Program akan membuat dua file data di folder yang sama:
- `pengenceran.cfg` — pengaturan desimal & kerapatan
- `pengenceran_history.txt` — riwayat perhitungan

## Contoh

Stok formalin 35%, massa awal 1.000 gram, target kadar 33%:

```
35% × 1.000 = 33% × m₂
m₂ = 1.060,61 gram
air ditambahkan = 60,61 gram
```

## Lisensi

Bebas digunakan dan dimodifikasi.
