# Parallel Newton Divided Difference (Koefisien Polinom)

Program komputasi paralel untuk menghitung **koefisien interpolasi Newton** dengan metode **Newton Divided Difference**, ditargetkan untuk **MacBook Pro M1 2020 (8 core)**.

Bahasa: **C++17 + OpenMP** (`taskloop` pada loop `i` tiap `level`).

**Repositori:** [github.com/FarisNaufaldi/uas-newton-parallel](https://github.com/FarisNaufaldi/uas-newton-parallel/tree/main)

## Isi proyek

| File | Keterangan |
|------|------------|
| `newton_parallel.cpp` | Program lengkap (satu file) |
| `Makefile` | Kompilasi dengan libomp |
| `makalah.tex` / `makalah.pdf` | Makalah UAS (LaTeX + PDF) |
| `hasil_benchmark.csv` | Hasil benchmark (detik) |
| `output_polinom_newton.txt` | Contoh polinom (**n = 8** titik, bukan benchmark) |
| `plot_benchmark.py` | Skrip grafik dari CSV |
| `grafik_*.png` | Grafik benchmark (setelah `make plot`) |

## Dua ukuran n dalam program

| Penggunaan | Nilai default | Fungsi |
|------------|---------------|--------|
| **Benchmark** | `n_benchmark = 32768` | Mengukur \(T_1\), \(T_p\), speedup, efisiensi |
| **Contoh polinom** | `DEFAULT_N_OUTPUT = 8` | Menulis `output_polinom_newton.txt` + tampilan terminal |

Benchmark memakai ribuan titik; file polinom sengaja kecil agar mudah dibaca dosen.

## Cara menjalankan program dan menghasilkan grafik

### Ringkasan (setelah dependency terpasang)

```bash
cd "/Users/a/ranalog uas cursor"   # sesuaikan path folder Anda
make run                           # kompilasi + benchmark → hasil_benchmark.csv
make plot                          # baca CSV → grafik_*.png
```

Atau dalam satu baris:

```bash
make run && make plot
```

**Keluaran yang dihasilkan:**

| Setelah | File |
|---------|------|
| `make run` | `hasil_benchmark.csv`, `output_polinom_newton.txt` + tabel di terminal |
| `make plot` | `grafik_waktu.png`, `grafik_speedup.png`, `grafik_efisiensi.png`, `grafik_komparasi.png` |

Buka grafik dari Finder atau:

```bash
open grafik_waktu.png grafik_speedup.png grafik_efisiensi.png grafik_komparasi.png
```

---

### Langkah 1 — Masuk ke folder proyek

```bash
cd "/Users/a/ranalog uas cursor"
```

### Langkah 2 — Pasang dependency (sekali saja)

```bash
xcode-select --install
brew install libomp
```

Untuk grafik, `make plot` otomatis membuat virtualenv Python dan menginstal `matplotlib` (target `make venv`).

### Langkah 3 — Kompilasi

```bash
make
```

### Langkah 4 — Jalankan benchmark

```bash
./newton_parallel
```

atau:

```bash
make run
```

Program akan:

1. Membuat data uji `f(x) = x³ − 2x + 1` dengan **32768** titik (`x_i = i`) untuk benchmark
2. Menulis contoh polinom Newton dengan **8** titik ke `output_polinom_newton.txt`
3. Verifikasi koefisien serial vs paralel (8 thread)
4. **Warm-up** serial + paralel (8 thread)
5. Mengukur **baseline serial sekali**, lalu benchmark untuk thread **1, 2, 4, 8**
6. Menampilkan tabel (**waktu dalam detik**) dan menyimpan `hasil_benchmark.csv`

**Catatan:** Benchmark memakan waktu beberapa menit (`n=32768`, `repeat=10`, `inner_iters=5`). Tunggu sampai muncul baris `File tersimpan:`.

### Langkah 5 — Buat grafik dari CSV

Pastikan `hasil_benchmark.csv` sudah ada (dari Langkah 4), lalu:

```bash
make plot
```

Skrip `plot_benchmark.py` membaca `hasil_benchmark.csv` dan menulis empat file PNG di folder yang sama.

Jika ingin menggambar ulang tanpa menjalankan benchmark lagi:

```bash
make plot
```

### Argumen opsional program

```bash
./newton_parallel [n_benchmark] [repeat] [inner_iters]
```

Contoh (default):

```bash
./newton_parallel 32768 10 5
```

| Argumen | Default | Arti |
|---------|---------|------|
| `n_benchmark` | 32768 | Jumlah titik (`x_i = i`) |
| `repeat` | 10 | Pengulangan luar (rata-rata waktu) |
| `inner_iters` | 5 | Pengulangan dalam per pengukuran |

Setelah mengubah argumen, jalankan ulang `./newton_parallel` (atau `make run`) lalu `make plot` agar grafik mengikuti data terbaru.

## Membaca output benchmark

### Terminal / CSV

| Kolom | Arti |
|-------|------|
| Thread/Worker | Jumlah thread OpenMP (1, 2, 4, 8) |
| T Serial (s) | Baseline **serial** (detik), **sama** di semua baris |
| T Parallel (s) | Waktu versi **paralel** (detik) |
| Speedup | `T Serial / T Parallel` |
| Efisiensi | `(Speedup / thread) × 100%` |
| Selisih | Maks. \|a_k serial − a_k paralel\| |

Waktu diukur dalam **milidetik** di dalam program, ditampilkan sebagai **detik** di tabel/CSV.

**Baris 1 thread:** OpenMP hanya aktif jika `num_threads > 1` dan `parallel=true`. Untuk `p=1`, jalur serial → `T Parallel = T Serial`, speedup = 1.

### Contoh hasil (MacBook Pro M1, tanpa threshold)

| Thread | T Serial (s) | T Parallel (s) | Speedup | Efisiensi |
|--------|--------------|----------------|---------|-----------|
| 1 | 0,911 | 0,911 | 1,00 | 100% |
| 2 | 0,911 | 0,677 | 1,35 | 67% |
| 4 | 0,911 | 0,593 | **1,54** | **38%** |
| 8 | 0,911 | 1,396 | 0,65 | 8% |

Angka dapat sedikit berbeda tiap run (noise OS). **Selisih koefisien = 0.**

### Polinom contoh (`output_polinom_newton.txt`)

- **8 titik** (`x_i = 0, …, 7`), fungsi uji \(f(x)=x^3-2x+1\)
- Untuk fungsi derajat 3, koefisien \(a_4,\ldots,a_7\) mendekati **0** — wajar, bukan bug
- **Bukan** output benchmark \(n=32768\)

## Algoritma (ringkas, sesuai kode)

1. **Data:** `x_i = i`, `y_i = f(x_i)`, `f(x) = x³ − 2x + 1`.
2. **Dua buffer:** `prev`, `curr`; untuk `level = 1, …, n−1`:  
   `curr[i] = (prev[i+1] − prev[i]) / (x[i+level] − x[i])`, `coef[level] = curr[0]`, lalu `prev.swap(curr)`.
3. **Paralel:** jika `parallel && num_threads > 1` → satu region `#pragma omp parallel`, loop `level` di `omp single`, loop `i` di `#pragma omp taskloop grainsize(4096)`.
4. **Serial antarlevel:** `level+1` menunggu seluruh `curr` pada `level` selesai (dependency).

### Tanpa threshold adaptif

Setiap level memakai `taskloop` (termasuk level akhir dengan sedikit elemen). `grainsize(4096)` = ukuran bongkahan task OpenMP, **bukan** ambang minimal elemen.

## Mengapa speedup tidak ideal?

| Faktor | Penjelasan |
|--------|------------|
| **Amdahl** | Rantai `n−1` level harus berurutan |
| **Kerja menurun** | Tiap level: `n−level` iterasi |
| **Sinkronisasi** | Barrier implisit `taskloop` tiap level |
| **8 thread** | Sering **lebih lambat** dari serial pada M1 |

- Speedup ideal linear: \(S_p = p\).
- Garis \(S_p = 1\) pada grafik = **batas impas**.
- Hasil terbaik pada pengujian ini: **4 thread** (speedup ≈ **1,54**).

**Stabilitas numerik:** gunakan `x_i = i`. Grid `[-1,1]` rapat dengan `n` besar mudah NaN.

## Grafik benchmark

Dihasilkan oleh `make plot` (lihat **Langkah 5** di atas). Membutuhkan `hasil_benchmark.csv` dari `make run` / `./newton_parallel`.

| File | Isi |
|------|-----|
| `grafik_waktu.png` | T Serial vs T Parallel (detik) |
| `grafik_speedup.png` | Speedup vs ideal \(S_p=p\) vs impas \(S_p=1\) |
| `grafik_efisiensi.png` | Efisiensi (%) per thread |
| `grafik_komparasi.png` | Ketiga metrik dalam satu gambar |

## Verifikasi

- Selisih koefisien serial vs paralel harus **0** (`max_abs_diff`).
- Jika **WARNING NaN/Inf**, kurangi `n_benchmark`.

## Bersihkan build

```bash
make clean
```

## Makalah

Pseudocode, analisis kompleksitas, dan tabel hasil ada di `makalah.pdf` / `makalah.tex` (selaras dengan `newton_parallel.cpp`).
