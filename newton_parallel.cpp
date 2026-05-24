/**
 * =============================================================================
 * Parallel Newton Divided Difference — Koefisien Polinom Interpolasi
 * Rancangan dan Analisa Algoritma (UAS)
 *
 * Topik: Parallel Polynomial Interpolation (Newton Divided Difference)
 * Target: MacBook Pro M1 2020 (8 core), tanpa CUDA
 * Bahasa: C++17 + OpenMP taskloop (utama, efisien untuk banyak level)
 *         Fallback: GCD (macOS) / std::thread
 *
 * Kompilasi (macOS):
 *   brew install libomp
 *   make
 *   ./newton_parallel
 *
 * Opsi CLI:
 *   ./newton_parallel [n_benchmark] [repeat] [inner_iters]
 *   Default: 32768 10 5
 *   (Tanpa threshold: loop i diparalelkan di setiap level)
 * =============================================================================
 *
 * --- Newton Divided Difference ---
 * Interpolasi Newton: P(x) = a_0 + a_1(x-x_0) + a_2(x-x_0)(x-x_1) + ...
 * Koefisien a_k = f[x_0, ..., x_k] dari tabel divided difference.
 *
 * Dua-buffer per level L:
 *   curr[i] = (prev[i+1]-prev[i]) / (x[i+L]-x[i]),  coef[L] = curr[0]
 *
 * --- Paralelisasi loop i (level sama) ---
 * Untuk L tetap, setiap curr[i] independen → dapat diparalelkan.
 *
 * --- Antarlevel serial (dependency) ---
 * Level L+1 butuh seluruh vektor prev hasil level L.
 *
 * --- Speedup tidak ideal ---
 * (1) Rantai O(n) level dengan barrier tiap level (Amdahl)
 * (2) Kerja per level menurun: n-1, n-2, ..., 1
 * (3) Overhead sinkronisasi per level (loop level harus serial di luar parallel)
 *
 * --- Stabilitas numerik ---
 * Dengan n titik, interpolan berderajat (n-1); DD orde tinggi pada grid
 * grid [-1,1] rapat. Node x_i = i (jarak 1) stabil hingga n besar;
 * inner_iters opsional untuk menambah beban pengukuran.
 * =============================================================================
 */

 #include <algorithm>
 #include <chrono>
 #include <cmath>
 #include <cstdlib>
 #include <fstream>
 #include <iomanip>
 #include <iostream>
 #include <limits>
 #include <sstream>
 #include <string>
 #include <thread>
 #include <vector>
 
 #ifdef _OPENMP
 #include <omp.h>
 #endif
 
 #if defined(__APPLE__) && !defined(_OPENMP)
 #include <dispatch/dispatch.h>
 #endif
 
 static constexpr int DEFAULT_N_BENCH = 32768;
 static constexpr int DEFAULT_N_OUTPUT = 8;
 static constexpr int DEFAULT_REPEAT = 10;
 static constexpr int DEFAULT_INNER_ITERS = 5;
 static constexpr int THREAD_COUNTS[] = {1, 2, 4, 8};
 static constexpr int NUM_THREAD_CONFIGS =
     static_cast<int>(sizeof(THREAD_COUNTS) / sizeof(THREAD_COUNTS[0]));
 
 static inline double f_test(double x) {
     return x * x * x - 2.0 * x + 1.0;
 }
 
 static bool has_non_finite(const std::vector<double>& v) {
     for (double a : v) {
         if (!std::isfinite(a)) return true;
     }
     return false;
 }
 
 static double max_abs_diff(const std::vector<double>& a,
                            const std::vector<double>& b) {
     double m = 0.0;
     const std::size_t n = std::min(a.size(), b.size());
     for (std::size_t i = 0; i < n; ++i) {
         m = std::max(m, std::abs(a[i] - b[i]));
     }
     return m;
 }
 
 static void generate_data(std::vector<double>& x, std::vector<double>& y, int n) {
     if (n < 2) {
         std::cerr << "Error: n minimal 2.\n";
         std::exit(1);
     }
     x.resize(static_cast<std::size_t>(n));
     y.resize(static_cast<std::size_t>(n));
     // x_i = i: jarak antar-node tetap → divided difference stabil untuk n besar
     for (int i = 0; i < n; ++i) {
         x[static_cast<std::size_t>(i)] = static_cast<double>(i);
         y[static_cast<std::size_t>(i)] = f_test(x[static_cast<std::size_t>(i)]);
     }
 }
 
 // Inti perhitungan (buffer sudah dialokasi; hindari alloc di dalam benchmark)
 static void newton_coef_compute(const std::vector<double>& x,
                                 const std::vector<double>& y,
                                 std::vector<double>& coef,
                                 std::vector<double>& prev,
                                 std::vector<double>& curr,
                                 int num_threads, bool parallel) {
     const int n = static_cast<int>(x.size());
     coef.resize(static_cast<std::size_t>(n));
     prev = y;
     if (static_cast<int>(curr.size()) < n) {
         curr.resize(static_cast<std::size_t>(n));
     }
 
     coef[0] = y[0];
 
     auto compute_range = [&](int level, int i_begin, int i_end) {
         for (int i = i_begin; i < i_end; ++i) {
             const double denom = x[static_cast<std::size_t>(i + level)] -
                                  x[static_cast<std::size_t>(i)];
             curr[static_cast<std::size_t>(i)] =
                 (prev[static_cast<std::size_t>(i + 1)] -
                  prev[static_cast<std::size_t>(i)]) /
                 denom;
         }
     };
 
     if (parallel && num_threads > 1) {
 #ifdef _OPENMP
         // Satu region paralel; loop level serial di omp single; loop i via taskloop
         omp_set_dynamic(0);
         omp_set_num_threads(num_threads);
 #pragma omp parallel num_threads(num_threads) default(none) \
     shared(x, prev, curr, coef, n)
 #pragma omp single
         {
             for (int level = 1; level < n; ++level) {
                 const int count = n - level;
 #pragma omp taskloop shared(prev, curr, x, level) grainsize(4096)
                 for (int i = 0; i < count; ++i) {
                     const double denom = x[static_cast<std::size_t>(i + level)] -
                                          x[static_cast<std::size_t>(i)];
                     curr[static_cast<std::size_t>(i)] =
                         (prev[static_cast<std::size_t>(i + 1)] -
                          prev[static_cast<std::size_t>(i)]) /
                         denom;
                 }
                 coef[static_cast<std::size_t>(level)] = curr[0];
                 prev.swap(curr);
             }
         }
         return;
 #elif defined(__APPLE__)
         dispatch_queue_t q = dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0);
         for (int level = 1; level < n; ++level) {
             const int count = n - level;
             const int workers = num_threads;
             const int chunk = (count + workers - 1) / workers;
             dispatch_apply(static_cast<size_t>(workers), q, ^(size_t w) {
                 const int i0 = static_cast<int>(w) * chunk;
                 const int i1 = std::min(count, i0 + chunk);
                 for (int i = i0; i < i1; ++i) {
                     const double denom = x[static_cast<std::size_t>(i + level)] -
                                          x[static_cast<std::size_t>(i)];
                     curr[static_cast<std::size_t>(i)] =
                         (prev[static_cast<std::size_t>(i + 1)] -
                          prev[static_cast<std::size_t>(i)]) /
                         denom;
                 }
             });
             coef[static_cast<std::size_t>(level)] = curr[0];
             prev.swap(curr);
         }
         return;
 #else  // tanpa OpenMP, tanpa Apple
         for (int level = 1; level < n; ++level) {
             const int count = n - level;
             std::vector<std::thread> pool;
             const int workers = num_threads;
             const int chunk = (count + workers - 1) / workers;
             for (int w = 0; w < workers; ++w) {
                 const int i0 = w * chunk;
                 const int i1 = std::min(count, i0 + chunk);
                 if (i0 >= i1) continue;
                 pool.emplace_back(compute_range, level, i0, i1);
             }
             for (auto& th : pool) th.join();
             coef[static_cast<std::size_t>(level)] = curr[0];
             prev.swap(curr);
         }
         return;
 #endif
     }
 
     for (int level = 1; level < n; ++level) {
         const int count = n - level;
         compute_range(level, 0, count);
         coef[static_cast<std::size_t>(level)] = curr[0];
         prev.swap(curr);
     }
 }
 
 static std::vector<double> newton_coef_serial(const std::vector<double>& x,
                                               const std::vector<double>& y) {
     std::vector<double> coef, prev, curr;
     newton_coef_compute(x, y, coef, prev, curr, 1, false);
     return coef;
 }
 
 static std::vector<double> newton_coef_parallel(const std::vector<double>& x,
                                                 const std::vector<double>& y,
                                                 int num_threads) {
     std::vector<double> coef, prev, curr;
     newton_coef_compute(x, y, coef, prev, curr, num_threads, true);
     return coef;
 }
 
 static std::string format_newton_polynomial(const std::vector<double>& coef,
                                             const std::vector<double>& x,
                                             int n_show) {
     const int n = static_cast<int>(std::min(
         {coef.size(), x.size(), static_cast<std::size_t>(n_show)}));
     std::ostringstream oss;
     oss << std::setprecision(10);
     oss << "P(x) = ";
 
     for (int k = 0; k < n; ++k) {
         const double ak = coef[static_cast<std::size_t>(k)];
         if (k > 0) {
             oss << (ak >= 0.0 ? " + " : " - ");
         }
         const double mag = std::abs(ak);
         if (k == 0) {
             oss << mag;
         } else {
             oss << mag;
             for (int j = 0; j < k; ++j) {
                 oss << "(x - " << x[static_cast<std::size_t>(j)] << ")";
             }
         }
     }
     if (n < static_cast<int>(coef.size())) {
         oss << " + ... (derajat " << (coef.size() - 1) << ")";
     }
     return oss.str();
 }
 
 struct BenchRow {
     int threads;
     double t_serial_ms;
     double t_parallel_ms;
     double speedup;
     double efficiency_pct;
     double max_diff;
 };
 
 static double mean_ms(const std::vector<double>& samples_ms) {
     double s = 0.0;
     for (double v : samples_ms) s += v;
     return s / static_cast<double>(samples_ms.size());
 }
 
 // Baseline serial diukur sekali (satu nilai untuk semua baris thread)
 static double measure_serial_baseline(const std::vector<double>& x,
                                       const std::vector<double>& y, int repeat,
                                       int inner_iters) {
     std::vector<double> coef, prev, curr;
     std::vector<double> samples(static_cast<std::size_t>(repeat));
     for (int r = 0; r < repeat; ++r) {
         auto t0 = std::chrono::high_resolution_clock::now();
         for (int k = 0; k < inner_iters; ++k) {
             newton_coef_compute(x, y, coef, prev, curr, 1, false);
         }
         auto t1 = std::chrono::high_resolution_clock::now();
         samples[static_cast<std::size_t>(r)] =
             std::chrono::duration<double, std::milli>(t1 - t0).count();
     }
     return mean_ms(samples);
 }
 
 static BenchRow run_benchmark_parallel(const std::vector<double>& x,
                                        const std::vector<double>& y,
                                        int num_threads, int repeat,
                                        int inner_iters, double t_serial_baseline,
                                        const std::vector<double>& coef_ref) {
     BenchRow row{};
     row.threads = num_threads;
     row.t_serial_ms = t_serial_baseline;
 
     // 1 worker: tidak masuk cabang OpenMP (num_threads > 1), alur = serial murni
     if (num_threads <= 1) {
         row.t_parallel_ms = t_serial_baseline;
         row.speedup = 1.0;
         row.efficiency_pct = 100.0;
         std::vector<double> coef_chk;
         std::vector<double> prev, curr;
         newton_coef_compute(x, y, coef_chk, prev, curr, 1, true);
         row.max_diff = max_abs_diff(coef_ref, coef_chk);
         return row;
     }
 
     std::vector<double> coef_par, prev, curr;
     std::vector<double> parallel_samples(static_cast<std::size_t>(repeat));
 
     for (int r = 0; r < repeat; ++r) {
         auto t0 = std::chrono::high_resolution_clock::now();
         for (int k = 0; k < inner_iters; ++k) {
             newton_coef_compute(x, y, coef_par, prev, curr, num_threads, true);
         }
         auto t1 = std::chrono::high_resolution_clock::now();
         parallel_samples[static_cast<std::size_t>(r)] =
             std::chrono::duration<double, std::milli>(t1 - t0).count();
     }
 
     row.t_parallel_ms = mean_ms(parallel_samples);
     row.speedup = row.t_serial_ms / row.t_parallel_ms;
     row.efficiency_pct = (row.speedup / static_cast<double>(num_threads)) * 100.0;
     row.max_diff = max_abs_diff(coef_ref, coef_par);
     return row;
 }
 
 static inline double ms_to_sec(double ms) { return ms / 1000.0; }
 
 int main(int argc, char* argv[]) {
     int n_bench = DEFAULT_N_BENCH;
     int repeat = DEFAULT_REPEAT;
     int inner_iters = DEFAULT_INNER_ITERS;
 
     if (argc >= 2) n_bench = std::atoi(argv[1]);
     if (argc >= 3) repeat = std::atoi(argv[2]);
     if (argc >= 4) inner_iters = std::atoi(argv[3]);
 
     std::cout << "=== Parallel Newton Divided Difference ===\n";
     std::cout << "Fungsi uji: f(x) = x^3 - 2x + 1\n";
     std::cout << "n_benchmark = " << n_bench << "\n";
     std::cout << "threshold: tidak digunakan (paralel setiap level)\n";
     std::cout << "repeat = " << repeat << ", inner_iters = " << inner_iters << "\n";
 
 #ifdef _OPENMP
     omp_set_dynamic(0);
     std::cout << "Paralel: OpenMP taskloop (max threads = " << omp_get_max_threads()
               << ")\n";
 #elif defined(__APPLE__)
     std::cout << "Paralel: Grand Central Dispatch\n";
 #else
     std::cout << "Paralel: std::thread\n";
 #endif
 
     std::vector<double> x_bench, y_bench;
     generate_data(x_bench, y_bench, n_bench);
 
     std::vector<double> x_out, y_out;
     generate_data(x_out, y_out, DEFAULT_N_OUTPUT);
 
     std::vector<double> coef_ref = newton_coef_serial(x_bench, y_bench);
     if (has_non_finite(coef_ref)) {
         std::cout << "WARNING: Koefisien benchmark mengandung NaN/Inf!\n";
         std::cout << "         Kurangi n_benchmark atau gunakan node x_i = i.\n";
     }
 
     std::vector<double> coef_out = newton_coef_serial(x_out, y_out);
     const std::string poly_str =
         format_newton_polynomial(coef_out, x_out, DEFAULT_N_OUTPUT);
 
     std::cout << "\n--- Contoh Polinom Newton (n = " << DEFAULT_N_OUTPUT << ") ---\n";
     std::cout << poly_str << "\n";
 
     {
         std::ofstream fout("output_polinom_newton.txt");
         if (!fout) {
             std::cerr << "Gagal menulis output_polinom_newton.txt\n";
             return 1;
         }
         fout << "Fungsi uji: f(x) = x^3 - 2x + 1\n";
         fout << "Jumlah titik: " << DEFAULT_N_OUTPUT << "\n\n";
         fout << poly_str << "\n\n";
         fout << "Koefisien a_k:\n";
         fout << std::setprecision(12);
         for (int k = 0; k < DEFAULT_N_OUTPUT; ++k) {
             fout << "a[" << k << "] = " << coef_out[static_cast<std::size_t>(k)]
                  << "  (x_" << k << " = " << x_out[static_cast<std::size_t>(k)] << ")\n";
         }
     }
 
     // Verifikasi paralel (8 thread) vs serial
     {
         std::vector<double> coef_chk =
             newton_coef_parallel(x_bench, y_bench, 8);
         const double d = max_abs_diff(coef_ref, coef_chk);
         std::cout << "Verifikasi serial vs paralel (8 thread), max |Δa_k| = "
                   << std::scientific << d << "\n";
         if (!std::isfinite(d) || d > 1e-9) {
             std::cout << "WARNING: Selisih koefisien lebih besar dari toleransi 1e-9.\n";
         }
         std::cout << std::defaultfloat;
     }
 
     // Warm-up
     {
         std::vector<double> c, p, cu;
         newton_coef_compute(x_bench, y_bench, c, p, cu, 1, false);
         newton_coef_compute(x_bench, y_bench, c, p, cu, 8, true);
     }
 
     std::cout << "\nMengukur baseline serial (satu kali untuk semua baris thread)...\n";
     const double t_serial_baseline =
         measure_serial_baseline(x_bench, y_bench, repeat, inner_iters);
     std::cout << "T Serial baseline = " << std::fixed << std::setprecision(4)
               << ms_to_sec(t_serial_baseline) << " detik ("
               << t_serial_baseline << " ms)\n";
 
     std::vector<BenchRow> results;
     results.reserve(NUM_THREAD_CONFIGS);
     for (int t : THREAD_COUNTS) {
         results.push_back(run_benchmark_parallel(x_bench, y_bench, t, repeat,
                                                  inner_iters, t_serial_baseline,
                                                  coef_ref));
     }
 
     bool any_bad = false;
     for (const auto& row : results) {
         if (!std::isfinite(row.t_serial_ms) || !std::isfinite(row.t_parallel_ms) ||
             !std::isfinite(row.speedup) || !std::isfinite(row.efficiency_pct) ||
             !std::isfinite(row.max_diff)) {
             any_bad = true;
         }
     }
     if (any_bad) {
         std::cout << "WARNING: Benchmark menghasilkan NaN/Inf pada metrik!\n";
     }
 
     std::cout << "\nHASIL BENCHMARK KOEFISIEN NEWTON (waktu dalam detik)\n";
     std::cout << std::setw(15) << "Thread/Worker" << " | " << std::setw(12)
               << "T Serial (s)" << " | " << std::setw(12) << "T Parallel (s)"
               << " | " << std::setw(8) << "Speedup" << " | " << std::setw(10)
               << "Efisiensi" << " | " << "Selisih\n";
     std::cout << std::string(90, '-') << "\n";
 
     std::cout << std::fixed << std::setprecision(4);
     for (const auto& row : results) {
         std::cout << std::setw(15) << row.threads << " | " << std::setw(12)
                   << ms_to_sec(row.t_serial_ms) << " | " << std::setw(12)
                   << ms_to_sec(row.t_parallel_ms) << " | " << std::setw(8)
                   << row.speedup << " | " << std::setw(9) << row.efficiency_pct
                   << "% | " << std::scientific << std::setprecision(3)
                   << row.max_diff << "\n";
         std::cout << std::fixed << std::setprecision(4);
     }
 
     {
         std::ofstream csv("hasil_benchmark.csv");
         if (!csv) {
             std::cerr << "Gagal menulis hasil_benchmark.csv\n";
             return 1;
         }
         csv << "Thread,T Serial (s),T Parallel (s),Speedup,Efisiensi,Selisih\n";
         csv << std::fixed << std::setprecision(6);
         for (const auto& row : results) {
             csv << row.threads << "," << ms_to_sec(row.t_serial_ms) << ","
                 << ms_to_sec(row.t_parallel_ms) << "," << row.speedup << ","
                 << row.efficiency_pct << "," << std::scientific
                 << std::setprecision(10) << row.max_diff << "\n";
             csv << std::fixed << std::setprecision(6);
         }
     }
 
     std::cout << "\n--- Serial vs T Paralel (1 worker) ---\n";
     std::cout << "Keduanya menjalankan loop yang sama (tanpa OpenMP) karena program "
                  "hanya\n";
     std::cout << "mengaktifkan taskloop jika thread > 1. Baris 1 worker: T paralel "
                  "= T serial\n";
     std::cout << "baseline; speedup = 1. Selisih kecil pada pengukuran terpisah "
                  "hanya noise.\n";
 
     std::cout << "\nFile tersimpan:\n";
     std::cout << "  - hasil_benchmark.csv\n";
     std::cout << "  - output_polinom_newton.txt\n";
 
     std::cout << "\n--- Catatan akademik ---\n";
     std::cout << "Paralelisasi hanya pada loop i per level; antarlevel bergantung (Amdahl).\n";
     std::cout << "Kerja O(n^2) tetapi sinkronisasi O(n) level membatasi speedup ideal.\n";
     std::cout << "Untuk n sangat besar, DD orde tinggi tidak stabil (bukan bug paralel).\n";
     std::cout << "inner_iters menambah beban tanpa menaikkan derajat interpolan.\n";
 
     return 0;
 }