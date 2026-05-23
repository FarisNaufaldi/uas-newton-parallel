# Unggah proyek ke GitHub (untuk dosen)

Repositori git lokal sudah siap (branch `main`, commit awal). Ikuti langkah berikut **sekali** di terminal.

## 1. Login GitHub (jika belum)

```bash
gh auth login
```

Pilih: GitHub.com → HTTPS → Login with browser (atau token).

## 2. Buat repositori di akun Anda dan push

Ganti `NAMA-REPO` jika ingin nama lain (contoh: `uas-newton-parallel`):

```bash
cd "/Users/a/ranalog uas cursor"

gh repo create NAMA-REPO --public --source=. --remote=origin --push --description "UAS RAA: Parallel Newton Divided Difference (C++17/OpenMP)"
```

Perintah di atas membuat repo **public** di GitHub Anda dan mengunggah semua file proyek.

## Alternatif (tanpa `gh`)

1. Buka https://github.com/new  
2. Nama repo: `uas-newton-parallel` (kosongkan README — sudah ada di folder)  
3. Klik **Create repository**  
4. Di terminal:

```bash
cd "/Users/a/ranalog uas cursor"
git remote add origin https://github.com/USERNAME/uas-newton-parallel.git
git push -u origin main
```

(Ganti `USERNAME` dengan username GitHub Anda.)

## Yang bisa dilihat dosen

| Isi | File |
|-----|------|
| Kode program | `newton_parallel.cpp`, `Makefile` |
| Cara menjalankan | `README.md` |
| Makalah | `makalah.pdf`, `makalah.tex` |
| Hasil benchmark | `hasil_benchmark.csv`, `grafik_*.png` |

Link repo kirim ke dosen: `https://github.com/USERNAME/NAMA-REPO`
