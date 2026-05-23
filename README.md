# Parallel Newton Divided Difference (Koefisien Polinom)

Program komputasi paralel untuk menghitung **koefisien interpolasi Newton** dengan metode **Newton Divided Difference**, ditargetkan untuk **MacBook Pro M1 2020 (8 core)**.

Bahasa: **C++17 + OpenMP** (`taskloop` pada loop `i` tiap level).

## Isi proyek

| File | Keterangan |
|------|------------|
| `newton_parallel.cpp` | Program lengkap (satu file) |
| `Makefile` | Kompilasi dengan libomp |
| `makalah.tex` | Makalah LaTeX (Overleaf) |
| `hasil_benchmark.csv` | Hasil benchmark (detik) |
| `output_polinom_newton.txt` | Polinom contoh n=8 |
| `plot_benchmark.py` | Skrip grafik dari CSV |
| `grafik_*.png` | Grafik benchmark (setelah `make plot`) |

## Cara menjalankan program (langkah lengkap)

### Langkah 1 — Masuk ke folder proyek

```bash
cd "/Users/a/ranalog uas cursor"
```

### Langkah 2 — Pasang dependency (sekali saja)

```bash
xcode-select --install
brew install libomp
```

- **Xcode Command Line Tools** — compiler `clang++`
- **libomp** — runtime OpenMP di Apple Silicon

### Langkah 3 — Kompilasi

```bash
make
```

Kompilasi manual (jika `make` gagal):

```bash
LIBOMP=$(brew --prefix libomp)
clang++ -std=c++17 -O3 -Xpreprocessor -fopenmp newton_parallel.cpp \
  -I"$LIBOMP/include" -L"$LIBOMP/lib" -lomp -o newton_parallel
```

### Langkah 4 — Jalankan program

```bash
./newton_parallel
```

Program akan:

1. Membuat data uji `f(x) = x³ − 2x + 1` dengan `n = 32768` titik (`x_i = i`)
2. Mengukur **baseline serial sekali**, lalu koefisien paralel untuk thread 1, 2, 4, 8
3. Menampilkan tabel benchmark (**waktu dalam detik**)
4. Menyimpan `hasil_benchmark.csv` dan `output_polinom_newton.txt`

**Argumen opsional:**

```bash
./newton_parallel [n_benchmark] [repeat] [inner_iters]
```

Contoh:

```bash
./newton_parallel 32768 10 5
```

| Argumen | Default | Arti |
|---------|---------|------|
| `n_benchmark` | 32768 | Jumlah titik (node `x_i = i`) |
| `repeat` | 10 | Ulang pengukuran waktu (rata-rata) |
| `inner_iters` | 5 | Berapa kali hitung koefisien per pengukuran |

**Shortcut:**

```bash
make run
```

### Langkah 5 — Buat grafik (opsional)

```bash
make plot
```

Menghasilkan `grafik_waktu.png`, `grafik_speedup.png`, `grafik_efisiensi.png`, `grafik_komparasi.png`.

### Ringkasan perintah

```bash
cd "/Users/a/ranalog uas cursor"
brew install libomp          # sekali saja
make
./newton_parallel
make plot                    # opsional
```

### Perintah Langsung

```bash
cd "/Users/a/ranalog uas cursor"
brew install libomp          
make
./newton_parallel
make plot                    
```

### Perkiraan waktu jalan

- Benchmark default: sekitar **1–2 menit** di MacBook M1
- `make plot`: sekitar **10–20 detik** (pertama kali membuat `.venv` + matplotlib)

### Masalah umum

| Gejala | Solusi |
|--------|--------|
| `libomp not found` | `brew install libomp`, lalu `make` |
| `command not found: make` | `xcode-select --install` |
| WARNING NaN/Inf | Kurangi `n`, mis. `./newton_parallel 512 10 5` |
| Grafik error | Jalankan `./newton_parallel` dulu, lalu `make plot` |

## Membaca output benchmark

### Terminal

Tabel **HASIL BENCHMARK KOEFISIEN NEWTON (waktu dalam detik)**:

| Kolom | Arti |
|-------|------|
| Thread/Worker | Jumlah thread OpenMP (1, 2, 4, 8) |
| T Serial (s) | Baseline **serial** (detik), **sama** di semua baris |
| T Parallel (s) | Waktu versi **paralel** (detik) |
| Speedup | `T Serial / T Parallel` |
| Efisiensi | `(Speedup / thread) × 100%` |
| Selisih | Maks. \|a_k serial − a_k paralel\| |

**Baris 1 thread:** OpenMP hanya aktif jika `thread > 1`, jadi jalur sama dengan serial → `T Parallel = T Serial`, speedup = 1.

### Contoh hasil (MacBook Pro M1, tanpa threshold)

| Thread | T Serial (s) | T Parallel (s) | Speedup | Efisiensi |
|--------|--------------|----------------|---------|-----------|
| 1 | 0,958 | 0,958 | 1,00 | 100% |
| 2 | 0,958 | 0,681 | 1,41 | 70% |
| 4 | 0,958 | 0,556 | **1,72** | **43%** |
| 8 | 0,958 | 1,675 | 0,57 | 7% |

Angka dapat sedikit berbeda tiap run (noise OS). Selisih koefisien = 0.

### CSV

```csv
Thread,T Serial (s),T Parallel (s),Speedup,Efisiensi,Selisih
```

### Polinom contoh

`output_polinom_newton.txt` — bentuk Newton dengan **n = 8** titik (`x_i = 0, …, 7`).

## Algoritma

1. **Data:** `x_i = i`, `y_i = f(x_i)`, `f(x) = x³ − 2x + 1`.
2. **Dua buffer:** `prev`, `curr`; per level `L`:  
   `curr[i] = (prev[i+1] − prev[i]) / (x[i+L] − x[i])`, `coef[L] = curr[0]`, lalu tukar buffer.
3. **Paralel:** loop `i` pada **setiap level** (OpenMP `taskloop`) jika `thread > 1`.
4. **Serial antarlevel:** level `L+1` menunggu seluruh `curr` level `L` selesai (dependency).

### Tanpa threshold adaptif

Program **tidak** memakai parameter `threshold`. Setiap level memakai `taskloop` karena:

- Loop **level** tetap serial (tidak bisa diparalelkan).
- Hanya **satu** region `#pragma omp parallel` untuk seluruh rantai level.
- `grainsize(4096)` pada `taskloop` = ukuran bongkahan kerja per task, **bukan** ambang minimal elemen per level.

## Mengapa speedup tidak ideal?

| Faktor | Penjelasan |
|--------|------------|
| **Amdahl** | Rantai `n−1` level harus berurutan |
| **Kerja menurun** | Tiap level: `n−L` iterasi (level akhir kecil) |
| **Sinkronisasi** | Taskwait/barrier implisit tiap level |
| **8 thread** | Sering **lebih lambat** dari serial (overhead > gain) pada M1 |

- Speedup **ideal linear:** `S_p = p` (2→2, 4→4, 8→8).
- Garis **S_p = 1** pada grafik = **batas impas**, bukan speedup ideal.
- Hasil terbaik pada pengujian ini: **4 thread** (speedup ≈ 1,7).

**Stabilitas numerik:** gunakan `x_i = i`. Grid `[-1,1]` rapat dengan `n` besar mudah menghasilkan NaN.

## Grafik benchmark

| File | Isi |
|------|-----|
| `grafik_waktu.png` | T Serial vs T Parallel (detik) |
| `grafik_speedup.png` | Speedup aktual vs ideal `S_p=p` vs impas `S_p=1` |
| `grafik_efisiensi.png` | Efisiensi (%) per thread |
| `grafik_komparasi.png` | Ketiga metrik dalam satu gambar |

```bash
make plot
```

## Verifikasi

- Selisih koefisien serial vs paralel harus **0** (atau mendekati 0).
- Jika **WARNING NaN/Inf**, kurangi `n_benchmark`.

## Bersihkan build

```bash
make clean
```
