#!/usr/bin/env python3
"""
Membaca hasil_benchmark.csv dan menghasilkan grafik perbandingan:
  - grafik_waktu.png      (T Serial vs T Parallel)
  - grafik_speedup.png
  - grafik_efisiensi.png
  - grafik_komparasi.png  (3 panel dalam satu gambar)

Jalankan setelah ./newton_parallel:
  python3 plot_benchmark.py
"""

from __future__ import annotations

import csv
import sys
from pathlib import Path

CSV_NAME = "hasil_benchmark.csv"
OUT_DIR = Path(__file__).resolve().parent


def load_csv(path: Path) -> list[dict]:
    if not path.is_file():
        print(f"Error: {path} tidak ditemukan. Jalankan ./newton_parallel terlebih dahulu.")
        sys.exit(1)
    rows: list[dict] = []
    with path.open(newline="", encoding="utf-8") as f:
        reader = csv.DictReader(f)
        for row in reader:
            # Dukung CSV lama (ms) dan baru (detik)
            ts = row.get("T Serial (s)", row.get("T Serial", "0"))
            tp = row.get("T Parallel (s)", row.get("T Parallel", "0"))
            t_serial = float(ts)
            t_parallel = float(tp)
            if "T Serial (s)" not in row and t_serial > 50.0:
                t_serial /= 1000.0
                t_parallel /= 1000.0
            rows.append(
                {
                    "threads": int(row["Thread"]),
                    "t_serial": t_serial,
                    "t_parallel": t_parallel,
                    "speedup": float(row["Speedup"]),
                    "efisiensi": float(row["Efisiensi"]),
                    "selisih": float(row["Selisih"]),
                }
            )
    if not rows:
        print("Error: CSV kosong.")
        sys.exit(1)
    return rows


def plot_with_matplotlib(rows: list[dict], out_dir: Path) -> None:
    import matplotlib.pyplot as plt

    threads = [r["threads"] for r in rows]
    t_serial = [r["t_serial"] for r in rows]
    t_parallel = [r["t_parallel"] for r in rows]
    speedup = [r["speedup"] for r in rows]
    efisiensi = [r["efisiensi"] for r in rows]
    ideal_speedup = [float(t) for t in threads]

    labels = [str(t) for t in threads]
    x = range(len(threads))
    w = 0.35

    # --- Waktu ---
    fig, ax = plt.subplots(figsize=(8, 5))
    ax.bar([i - w / 2 for i in x], t_serial, width=w, label="Serial", color="#4C6EF5")
    ax.bar([i + w / 2 for i in x], t_parallel, width=w, label="Paralel", color="#12B886")
    ax.set_xticks(list(x))
    ax.set_xticklabels(labels)
    ax.set_xlabel("Jumlah thread / worker")
    ax.set_ylabel("Waktu rata-rata (detik)")
    ax.set_title("Perbandingan waktu komputasi koefisien Newton")
    ax.legend()
    ax.grid(axis="y", alpha=0.3)
    fig.tight_layout()
    fig.savefig(out_dir / "grafik_waktu.png", dpi=150)
    plt.close(fig)

    # --- Speedup ---
    fig, ax = plt.subplots(figsize=(8, 5))
    ax.plot(threads, speedup, marker="o", linewidth=2, color="#7950F2", label="Speedup aktual")
    ax.plot(
        threads,
        ideal_speedup,
        marker="s",
        linestyle="--",
        linewidth=1.5,
        color="#12B886",
        label="Speedup ideal linear ($S_p=p$)",
    )
    ax.axhline(1.0, color="#868E96", linestyle=":", linewidth=1, label="Batas impas ($S_p=1$)")
    ax.set_xticks(threads)
    ax.set_xlabel("Jumlah thread / worker")
    ax.set_ylabel("Speedup (T_serial / T_parallel)")
    ax.set_title("Speedup vs jumlah thread")
    ax.legend()
    ax.grid(alpha=0.3)
    fig.tight_layout()
    fig.savefig(out_dir / "grafik_speedup.png", dpi=150)
    plt.close(fig)

    # --- Efisiensi ---
    fig, ax = plt.subplots(figsize=(8, 5))
    bars = ax.bar(labels, efisiensi, color="#FA5252", edgecolor="white")
    ax.axhline(100.0, color="#868E96", linestyle="--", linewidth=1, label="Ideal (100%)")
    for bar, val in zip(bars, efisiensi):
        ax.text(
            bar.get_x() + bar.get_width() / 2,
            bar.get_height() + 1,
            f"{val:.1f}%",
            ha="center",
            va="bottom",
            fontsize=9,
        )
    ax.set_xlabel("Jumlah thread / worker")
    ax.set_ylabel("Efisiensi (%)")
    ax.set_title("Efisiensi = (Speedup / thread) × 100%")
    ax.legend()
    ax.grid(axis="y", alpha=0.3)
    fig.tight_layout()
    fig.savefig(out_dir / "grafik_efisiensi.png", dpi=150)
    plt.close(fig)

    # --- Gabungan 3 panel ---
    fig, axes = plt.subplots(1, 3, figsize=(14, 4.5))

    axes[0].bar([i - w / 2 for i in x], t_serial, width=w, label="Serial", color="#4C6EF5")
    axes[0].bar([i + w / 2 for i in x], t_parallel, width=w, label="Paralel", color="#12B886")
    axes[0].set_xticks(list(x))
    axes[0].set_xticklabels(labels)
    axes[0].set_xlabel("Thread")
    axes[0].set_ylabel("detik")
    axes[0].set_title("Waktu")
    axes[0].legend(fontsize=8)
    axes[0].grid(axis="y", alpha=0.3)

    axes[1].plot(threads, speedup, "o-", color="#7950F2", label="Aktual")
    axes[1].plot(threads, ideal_speedup, "s--", color="#12B886", label="Ideal $S_p=p$")
    axes[1].axhline(1.0, color="#868E96", linestyle=":", linewidth=1)
    axes[1].legend(fontsize=7)
    axes[1].set_xticks(threads)
    axes[1].set_xlabel("Thread")
    axes[1].set_ylabel("Speedup")
    axes[1].set_title("Speedup")
    axes[1].grid(alpha=0.3)

    axes[2].bar(labels, efisiensi, color="#FA5252")
    axes[2].axhline(100.0, color="#868E96", linestyle="--", linewidth=1)
    axes[2].set_xlabel("Thread")
    axes[2].set_ylabel("%")
    axes[2].set_title("Efisiensi")
    axes[2].grid(axis="y", alpha=0.3)

    fig.suptitle(
        "Benchmark Newton Divided Difference — f(x)=x³−2x+1, n=32768",
        fontsize=11,
        y=1.02,
    )
    fig.tight_layout()
    fig.savefig(out_dir / "grafik_komparasi.png", dpi=150, bbox_inches="tight")
    plt.close(fig)


def plot_svg_fallback(rows: list[dict], out_dir: Path) -> None:
    """SVG sederhana tanpa matplotlib (satu file gabungan)."""
    threads = [r["threads"] for r in rows]
    t_serial = [r["t_serial"] for r in rows]
    t_parallel = [r["t_parallel"] for r in rows]
    speedup = [r["speedup"] for r in rows]
    efisiensi = [r["efisiensi"] for r in rows]

    W, H = 900, 320
    pad = 50
    n = len(threads)
    slot = (W - 2 * pad) / max(n, 1)

    def bars(values_a, values_b, y_max, x0, title, unit):
        lines = [
            f'<text x="{x0 + (W-2*pad)/6}" y="24" text-anchor="middle" '
            f'font-family="sans-serif" font-size="13" font-weight="600">{title}</text>'
        ]
        for i, t in enumerate(threads):
            cx = x0 + pad + i * slot + slot / 2
            bw = slot * 0.22
            h_scale = (H - 80) / y_max
            h1 = values_a[i] * h_scale
            h2 = values_b[i] * h_scale
            base = H - 30
            lines.append(
                f'<rect x="{cx-bw-bw/2}" y="{base-h1}" width="{bw}" height="{h1}" fill="#4C6EF5"/>'
            )
            lines.append(
                f'<rect x="{cx}" y="{base-h2}" width="{bw}" height="{h2}" fill="#12B886"/>'
            )
            lines.append(
                f'<text x="{cx}" y="{H-8}" text-anchor="middle" font-size="10">{t}</text>'
            )
        lines.append(
            f'<text x="{x0+10}" y="{H/2}" transform="rotate(-90 {x0+10},{H/2})" '
            f'font-size="10">{unit}</text>'
        )
        return "\n".join(lines)

    y_time = max(max(t_serial), max(t_parallel)) * 1.1
    y_sp = max(max(speedup), 1.0) * 1.15
    y_ef = max(max(efisiensi), 100.0) * 1.1

    parts = [
        '<?xml version="1.0" encoding="UTF-8"?>',
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}">',
        '<rect width="100%" height="100%" fill="#fafafa"/>',
    ]
    # simplified: only efficiency as single chart in SVG
    parts.append(
        f'<text x="{W/2}" y="20" text-anchor="middle" font-family="sans-serif" '
        f'font-size="14" font-weight="600">Benchmark Newton (buka grafik_*.png jika ada matplotlib)</text>'
    )
    for i, (t, e) in enumerate(zip(threads, efisiensi)):
        cx = pad + i * slot + slot / 2
        h = e / y_ef * (H - 80)
        parts.append(
            f'<rect x="{cx-20}" y="{H-30-h}" width="40" height="{h}" fill="#FA5252"/>'
        )
        parts.append(f'<text x="{cx}" y="{H-8}" text-anchor="middle" font-size="10">{t}</text>')
        parts.append(
            f'<text x="{cx}" y="{H-35-h}" text-anchor="middle" font-size="9">{e:.1f}%</text>'
        )
    parts.append("</svg>")
    (out_dir / "grafik_fallback.svg").write_text("\n".join(parts), encoding="utf-8")


def main() -> None:
    # Agar matplotlib dapat menulis cache di folder proyek (macOS sandbox)
    mpl_dir = OUT_DIR / ".mplconfig"
    mpl_dir.mkdir(exist_ok=True)
    import os

    os.environ.setdefault("MPLCONFIGDIR", str(mpl_dir))

    csv_path = OUT_DIR / CSV_NAME
    rows = load_csv(csv_path)

    try:
        plot_with_matplotlib(rows, OUT_DIR)
        print("Grafik PNG tersimpan:")
        for name in (
            "grafik_waktu.png",
            "grafik_speedup.png",
            "grafik_efisiensi.png",
            "grafik_komparasi.png",
        ):
            print(f"  - {OUT_DIR / name}")
    except ImportError:
        print("matplotlib tidak terpasang — menulis grafik_fallback.svg")
        print("Pasang: python3 -m venv .venv && source .venv/bin/activate && pip install matplotlib")
        plot_svg_fallback(rows, OUT_DIR)


if __name__ == "__main__":
    main()
