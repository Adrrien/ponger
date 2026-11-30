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
HEADERS = ["Méthode", "Entités", "Fréquence (Hz)", "Perte (%)", "kbit/s par client",
           "Gain vs naïf (%)", "Compression (µs)", "Décompression (µs)",
           "Erreur moyenne (px)", "Erreur max (px)", "Désynchronisations"]

with open(source) as file:
    rows = list(csv.DictReader(file))

# Bandwidth of the naive method for each scenario, to compute the gain.
naive = {(r["entities"], r["hz"], r["loss"]): float(r["kbps_per_client"])
         for r in rows if r["method"] == "naive"}


def style_header(sheet):
    for cell in sheet[1]:
        cell.font = Font(bold=True, color="FFFFFF")
        cell.fill = PatternFill("solid", fgColor="4C72B0")
    for column in sheet.columns:
        sheet.column_dimensions[column[0].column_letter].width = max(14, len(str(column[0].value)) + 2)
    sheet.column_dimensions["A"].width = 30
    sheet.freeze_panes = "A2"


def line(r):
    kbps = float(r["kbps_per_client"])
    reference = naive[(r["entities"], r["hz"], r["loss"])]
    return [NAMES[r["method"]], int(r["entities"]), int(r["hz"]), round(float(r["loss"]) * 100),
            round(kbps, 1), round((1 - kbps / reference) * 100, 1),
            round(float(r["encode_us"]), 1), round(float(r["decode_us"]), 1),
            round(float(r["mean_error_px"]), 4), round(float(r["max_error_px"]), 4), int(r["desyncs"])]


workbook = Workbook()

summary = workbook.active
summary.title = "Résumé"
summary.append(HEADERS)
for r in rows:
    if r["entities"] == "100" and r["hz"] == "30" and float(r["loss"]) == 0.05:
        summary.append(line(r))
summary.append([])
summary.append(["Scénario de référence : 100 entités, 30 Hz, 5 % de perte, 4 clients, 10 s simulées."])
style_header(summary)

everything = workbook.create_sheet("Tous les tests")
everything.append(HEADERS)
for r in rows:
    everything.append(line(r))
style_header(everything)

workbook.save(output)
print("->", output)
