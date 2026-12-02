"""Converts benchmark.csv into an Excel file with French headers.

Usage: python3 scripts/export_excel.py <benchmark.csv> [output.xlsx]
"""
import csv
import sys

from openpyxl import Workbook
from openpyxl.styles import Font, PatternFill

source = sys.argv[1] if len(sys.argv) > 1 else "benchmark.csv"
output = sys.argv[2] if len(sys.argv) > 2 else "resultats.xlsx"

NAMES = {"naive": "Naïf", "quantized+bitpacking": "Quantification + bit packing",
         "+delta": "+ Delta", "+huffman": "+ Huffman", "+filter": "+ Filtrage"}
HEADERS = ["Taille", "Méthode", "Entités", "Fréquence (Hz)", "Perte (%)", "Paquets altérés (%)",
           "Checksum", "kbit/s par client", "Gain vs naïf (%)", "Compression (µs)",
           "Décompression (µs)", "Erreur quantif. moy. (px)", "Erreur quantif. max (px)",
           "Écart client/serveur (px)", "États faux (%)", "Paquets rejetés", "Désynchronisations"]

with open(source) as file:
    rows = list(csv.DictReader(file))


def scenario(r):
    return (r["entities"], r["hz"], r["loss"], r["corruption"], r["checksum"])


# Bandwidth of the naive method for each scenario, to compute the gain.
naive = {scenario(r): float(r["kbps_per_client"]) for r in rows if r["method"] == "naive"}


def line(r):
    kbps = float(r["kbps_per_client"])
    return [r["size"], NAMES[r["method"]], int(r["entities"]), int(r["hz"]),
            round(float(r["loss"]) * 100), round(float(r["corruption"]) * 100),
            "oui" if r["checksum"] == "1" else "non",
            round(kbps, 1), round((1 - kbps / naive[scenario(r)]) * 100, 1),
            round(float(r["encode_us"]), 1), round(float(r["decode_us"]), 1),
            round(float(r["quant_error_px"]), 4), round(float(r["quant_error_max_px"]), 4),
            round(float(r["state_error_px"]), 2), round(float(r["wrong_states_pct"]), 2),
            int(r["rejected"]), int(r["desyncs"])]


def sheet(workbook, title, keep, note=None):
    ws = workbook.create_sheet(title)
    ws.append(HEADERS)
    for r in rows:
        if keep(r):
            ws.append(line(r))
    if note:
        ws.append([])
        ws.append([note])
    for cell in ws[1]:
        cell.font = Font(bold=True, color="FFFFFF")
        cell.fill = PatternFill("solid", fgColor="4C72B0")
    for column in ws.columns:
        ws.column_dimensions[column[0].column_letter].width = max(12, len(str(column[0].value)) + 2)
    ws.column_dimensions["B"].width = 30
    ws.freeze_panes = "C2"


def reference(r):
    return r["hz"] == "30" and float(r["loss"]) == 0.05


workbook = Workbook()
workbook.remove(workbook.active)
sheet(workbook, "Petit-Moyen-Grand", lambda r: reference(r) and float(r["corruption"]) == 0,
      "Petit = 10 entités, moyen = 100, grand = 1000. 30 Hz, 5 % de perte, 4 clients, 10 s simulées.")
sheet(workbook, "Données altérées", lambda r: float(r["corruption"]) > 0,
      "2 % des paquets reçus ont 1 bit inversé. Sans checksum : le client ne voit pas l'erreur. "
      "Avec checksum (CRC32) : le paquet est rejeté comme un paquet perdu.")
sheet(workbook, "Fréquence et perte", lambda r: r["entities"] == "100" and float(r["corruption"]) == 0)
sheet(workbook, "Tous les tests", lambda r: True)
workbook.save(output)
print("->", output)
