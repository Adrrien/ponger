"""Draws the graphs of the report from benchmark.csv.

Usage: python3 scripts/plot_benchmark.py <benchmark.csv> [output folder]
"""
import csv
import os
import sys

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

source = sys.argv[1] if len(sys.argv) > 1 else "benchmark.csv"
output = sys.argv[2] if len(sys.argv) > 2 else "graphs"
os.makedirs(output, exist_ok=True)

with open(source) as file:
    rows = list(csv.DictReader(file))
for row in rows:
    for key in row:
        if key != "method":
            row[key] = float(row[key])

METHODS = ["naive", "quantized+bitpacking", "+delta", "+huffman", "+filter"]
LABELS = ["Naïf", "Quantif. +\nbit packing", "+ Delta", "+ Huffman", "+ Filtrage"]
COLORS = ["#999999", "#4c72b0", "#55a868", "#c44e52", "#8172b2"]
# Reference scenario: only one parameter changes in each graph.
REF = {"entities": 100, "hz": 30, "loss": 0.05}


def select(method, **fixed):
    return [r for r in rows if r["method"] == method
            and all(r[k] == v for k, v in fixed.items())]


def reference(method):
    return select(method, **REF)[0]


def save(name):
    plt.tight_layout()
    plt.savefig(os.path.join(output, name), dpi=150)
    plt.close()
    print("->", os.path.join(output, name))


# 1. Bandwidth of each method in the reference scenario.
values = [reference(m)["kbps_per_client"] for m in METHODS]
plt.figure(figsize=(8, 5))
bars = plt.bar(LABELS, values, color=COLORS)
plt.bar_label(bars, labels=[f"{v:.0f}" for v in values])
plt.ylabel("kbit/s par client")
plt.title("Bande passante par méthode (100 entités, 30 Hz, 5 % de perte)")
save("1_bande_passante.png")


# 2 and 3. Bandwidth when the number of entities or the frequency changes.
def line_graph(param, fixed, xlabel, title, name, log=False):
    plt.figure(figsize=(8, 5))
    for method, label, color in zip(METHODS, LABELS, COLORS):
        points = sorted(select(method, **fixed), key=lambda r: r[param])
        plt.plot([p[param] for p in points], [p["kbps_per_client"] for p in points],
                 marker="o", color=color, label=label.replace("\n", " "))
    if log:
        plt.xscale("log")
        plt.yscale("log")
    plt.xlabel(xlabel)
    plt.ylabel("kbit/s par client")
    plt.title(title)
    plt.grid(alpha=0.3)
    plt.legend()
    save(name)


line_graph("entities", {"hz": 30, "loss": 0.05}, "Nombre d'entités",
           "Bande passante selon le nombre d'entités (30 Hz, 5 % de perte)",
           "2_nombre_entites.png", log=True)
line_graph("hz", {"entities": 100, "loss": 0.05}, "Fréquence d'envoi (Hz)",
           "Bande passante selon la fréquence (100 entités, 5 % de perte)",
           "3_frequence.png")

# 4. Compression / decompression time.
encode = [reference(m)["encode_us"] for m in METHODS]
decode = [reference(m)["decode_us"] for m in METHODS]
x = range(len(METHODS))
plt.figure(figsize=(8, 5))
plt.bar([i - 0.2 for i in x], encode, width=0.4, label="Compression", color="#4c72b0")
plt.bar([i + 0.2 for i in x], decode, width=0.4, label="Décompression", color="#dd8452")
plt.xticks(list(x), LABELS)
plt.ylabel("µs par paquet")
plt.title("Temps de calcul par paquet (100 entités, 30 Hz)")
plt.legend()
save("4_temps.png")

# 5. Packet loss: bandwidth and desyncs.
plt.figure(figsize=(8, 5))
for method, label, color in zip(METHODS, LABELS, COLORS):
    points = sorted(select(method, entities=100, hz=30), key=lambda r: r["loss"])
    plt.plot([p["loss"] * 100 for p in points], [p["kbps_per_client"] for p in points],
             marker="o", color=color, label=label.replace("\n", " "))
desyncs = sum(r["desyncs"] for r in rows)
plt.xlabel("Paquets perdus (%)")
plt.ylabel("kbit/s par client")
plt.title(f"Perte de paquets (100 entités, 30 Hz) — désynchronisations : {desyncs:.0f}")
plt.grid(alpha=0.3)
plt.legend()
save("5_perte_paquets.png")

# 6. Error introduced by quantization.
mean_error = [reference(m)["mean_error_px"] for m in METHODS]
max_error = [reference(m)["max_error_px"] for m in METHODS]
plt.figure(figsize=(8, 5))
plt.bar([i - 0.2 for i in x], mean_error, width=0.4, label="Erreur moyenne", color="#55a868")
plt.bar([i + 0.2 for i in x], max_error, width=0.4, label="Erreur max", color="#c44e52")
plt.xticks(list(x), LABELS)
plt.ylabel("Erreur de position (pixels)")
plt.title("Erreur due à la quantification (100 entités, 30 Hz)")
plt.legend()
save("6_erreur_quantification.png")
