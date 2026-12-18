"""Workshop table data checked against manufacturer references, 2026-12-01.

Only the selected table is constructed. Unit equivalents are calculated from
one value instead of maintaining separate, potentially contradictory columns.
"""


def _inch_size(label):
    # Guhring decimal-equivalent chart, p. 1:
    # https://guhring.com/media/catalogs/lgbkp3ieki4.pdf
    # Letter I is .2720; .2770 is letter J.
    sizes = {"#43": .0890, "#36": .1065, "#29": .1360, "#25": .1495,
             "#21": .1590, "#7": .2010, "#3": .2130,
             "F": .2570, "I": .2720, "Q": .3320}
    if label in sizes:
        return sizes[label]
    if "/" in label:
        a, b = label.split("/")
        return int(a) / int(b)
    return float(label)


def _tap_text():
    # Guhring cut-tap chart/percentage equations and detailed metric choices:
    # https://guhring.com/media/catalogs/lgbkp3ieki4.pdf (pp. 1--2)
    # https://guhring.com/media/support/Tapping-Tap-Drill-Sizes-Metric.pdf
    # Values are selected practical drills, not one universal thread percentage.
    coarse = ((3, .5, 2.5), (4, .7, 3.3), (5, .8, 4.2), (6, 1, 5),
              (8, 1.25, 6.8), (10, 1.5, 8.5), (12, 1.75, 10.3),
              (14, 2, 12), (16, 2, 14))
    fine = ((8, 1, 7), (10, 1, 9), (10, 1.25, 8.8),
            (12, 1.25, 10.8), (12, 1.5, 10.5))
    unc = (("4", .112, 40, "#43"), ("6", .138, 32, "#36"),
           ("8", .164, 32, "#29"), ("10", .190, 24, "#25"),
           ("1/4", .25, 20, "#7"), ("5/16", .3125, 18, "F"),
           ("3/8", .375, 16, "5/16"), ("1/2", .5, 13, "27/64"))
    unf = (("10", .190, 32, "#21"), ("1/4", .25, 28, "#3"),
           ("5/16", .3125, 24, "I"), ("3/8", .375, 24, "Q"),
           ("1/2", .5, 20, "29/64"))
    lines = ["--- CUTTING-TAP DRILLS ---", "", "Selected starter drill sizes.",
             "% = approx. theoretical thread", "using Guhring's cut-tap equations.",
             "Not for forming taps. Check the", "tap maker, material and thread fit."]
    for title, rows in (("METRIC COARSE", coarse), ("METRIC FINE", fine)):
        lines += ["", "--- " + title + " ---", "THREAD | DRILL mm | %"]
        for diameter, pitch, drill in rows:
            percent = (diameter - drill) * 76.98 / pitch
            lines.append("M{:g}x{:g} | {:.2f} | {:.0f}".format(diameter, pitch, drill, percent))
    for title, rows in (("UNC", unc), ("UNF", unf)):
        lines += ["", "--- " + title + " ---", "THREAD | DRILL | in | %"]
        for name, diameter, tpi, label in rows:
            drill = _inch_size(label)
            percent = (diameter - drill) * tpi / .01299
            lines.append("{}-{} | {} | {:.4f} | {:.0f}".format(name, tpi, label, drill, percent))
    lines += ["", "Drill runout changes actual", "thread engagement. These sizes",
              "are not minor-diameter limits.", "Source: Guhring tap-drill data."]
    return "\n".join(lines)


def _drill_text():
    # Guhring decimal-equivalent chart, p. 1 (URL in _inch_size).
    lines = ["--- FRACTIONAL DRILLS ---", "", "SIZE | in | mm"]
    fractions = ("1/16", "1/8", "3/16", "1/4", "5/16", "3/8", "7/16",
                 "1/2", "9/16", "5/8", "3/4", "7/8", "1")
    letters = ("#43", "#36", "#29", "#25", "#21", "#7", "#3", "F", "I", "Q")
    for group in (fractions, letters):
        if group is letters:
            lines += ["", "--- NUMBER / LETTER ---", "SIZE | in | mm"]
        for label in group:
            inch = _inch_size(label)
            lines.append("{} | {:.4f} | {:.3f}".format(label, inch, inch * 25.4))
    lines += ["", "Nominal sizes; equivalents rounded.", "1 inch = exactly 25.4 mm.",
              "Source: Guhring decimal chart."]
    return "\n".join(lines)


def _morse_text():
    # Rates: Sherline, Morse taper specifications:
    # https://www.sherline.com/standard-dimensions-of-sherline-tools/
    # Socket-end diameters: Morse Cutting Tools, Master Catalog, p. 366:
    # https://catalogs.morsecuttingtools.com/data/mcd19enu/011/html/export/Master%20Catalog.pdf
    # Use Sherline's MT6 rate .62565, not the transposed .62655 in that catalog.
    import math
    diameters = (.35610, .47500, .70000, .93800, 1.23100, 1.74800, 2.49400)
    rates = (.62460, .59858, .59941, .60235, .62326, .63151, .62565)
    lines = ["--- MORSE TAPERS ---", "", "Nominal socket-end diameter (in)",
             "and diameter taper per foot.", "MT | DIA in | TAPER in/ft"]
    for size, (diameter, rate) in enumerate(zip(diameters, rates)):
        lines.append("{} | {:.5f} | {:.5f}".format(size, diameter, rate))
    lines += ["", "--- ANGLE FROM CENTERLINE ---", "MT | HALF-ANGLE deg"]
    for size, rate in enumerate(rates):
        angle = math.atan(rate / 24.0) * 180.0 / math.pi
        lines.append("{} | {:.4f}".format(size, angle))
    lines += ["", "Half-angle = atan(taper/24).", "There is no single MT angle.",
              "Reference dimensions only;", "verify the actual taper fit.",
              "Sources: Sherline taper rates;", "Morse Cutting Tools diameters."]
    return "\n".join(lines)


def table_text(mode):
    if mode == "TAP":
        return _tap_text()
    if mode == "DRILL":
        return _drill_text()
    if mode == "MORSE":
        return _morse_text()
    if mode == "CENTER":
        # KEO manufacturer catalog, p. 6, plain combined drills/countersinks.
        # Manufacturer-authored PDF hosted by its distributor:
        # https://ahbinc.com/get-document?file=AHB+-+Cutting+Tools%2FKEO+Cutter+Product+Catalog.pdf
        return """--- US CENTER DRILLS ---

Plain combined drill/countersink,
60-degree included center angle.
All dimensions below in inches.

SIZE | BODY | PILOT DIA
#1 | 1/8  | 3/64
#2 | 3/16 | 5/64
#3 | 1/4  | 7/64
#4 | 5/16 | 1/8
#5 | 7/16 | 3/16
#6 | 1/2  | 7/32
#7 | 5/8  | 1/4
#8 | 3/4  | 5/16

US size numbers: not DIN 333
or British center-drill numbers.
Pilot diameter is not the final
60-degree seat diameter.
Use the drawing's seat size.

Source: KEO catalog, plain type.
"""
    if mode == "CLEAR":
        # Through holes: ISO 273 medium series, reproduced in Alstom p. 9:
        # https://www.alstom.com/sites/alstom.com/files/2021/03/25/DTRF%20150210%20N%20EN%20Fastened%20Assemblies%20Design.pdf
        # Counterbore diameters only (not its separate through-hole selections):
        # https://www.husky.co/siteassets/documents/new_hs-534-supplier-quick-reference.pdf
        return """--- METRIC SCREW CLEARANCES ---

Through holes: ISO 273 medium.
C-bore: example socket-head
counterbore diameters (Husky).
All dimensions in mm.

SIZE | THROUGH | C-BORE DIA
M3  | 3.4  | 6.0
M4  | 4.5  | 8.0
M5  | 5.5  | 10.0
M6  | 6.6  | 11.0
M8  | 9.0  | 15.0
M10 | 11.0 | 18.0
M12 | 13.5 | 20.0
M16 | 17.5 | 26.0

The counterbores are examples,
not part of ISO 273. Head type,
washer, depth, fillet clearance
and tolerances need the actual
drawing/fastener specification.

Sources: ISO 273 / Alstom;
Husky HS534 rev.3, section 2.
"""
    if mode == "SURFACE":
        # TESA Rugosurf 90 G manual, section 22.5.1, English p. 115:
        # https://cdn.hoffmann-group.com/derivatives/2932367/originalpdf/user_manual__tesa_rugosurf_90g_en_de_fr-hshaef720a7ba6f95f2d9c1cb7c2592562f.pdf
        # Ra definitions: https://www.taylor-hobson.com/resource-center/blog/2022/july/what-are-surface-finish-amplitude-parameters
        rows = ((10, 12.5), (9, 6.3), (8, 3.2), (7, 1.6), (6, .8), (5, .4), (4, .2))
        lines = ["--- SURFACE ROUGHNESS / Ra ---", "", "Legacy N-grade reference.",
                 "GRADE | Ra um | Ra uin"]
        for grade, ra in rows:
            lines.append("N{} | {:g} | {:.1f}".format(grade, ra, ra / .0254))
        lines += ["", "uin values are unit conversions,", "rounded to 0.1 uin. Traditional",
                  "charts use preferred rounded", "values, e.g. N10: 500 uin.",
                  "", "Ra is arithmetic mean roughness.", "It is not Rz or RMS (Rq).",
                  "N grades do not define a", "universal 'good' finish or a",
                  "guaranteed turning capability.", "Use the drawing's parameter,",
                  "filter and evaluation conditions.", "", "Sources: TESA Rugosurf 90 G;",
                  "Taylor Hobson Ra definitions."]
        return "\n".join(lines)
    if mode == "HARDNESS":
        # Uddeholm, Heat Treatment of Tool Steels (10.2017), p. 18.
        # Use ONE conversion table: EN-ISO 18265:2013 basis, as printed.
        # https://www.uddeholm.com/app/uploads/sites/216/2024/05/Tech-Uddeholm-Heat-treatment-EN.pdf
        return """--- APPROX. STEEL HARDNESS ---

Uddeholm comparison table,
EN-ISO 18265:2013 basis.
For steels in this table's scope;
not a universal material conversion.

HRC | HBW | HV30 | UTS MPa
26 | 259 | 273 | 873
30 | 287 | 302 | 970
35 | 328 | 345 | 1111
40 | 373 | 392 | 1262
45 | 424 | 446 | 1425
50 | 488 | 513 | 1675
55 | 566 | 596 | 1979
57 | 603 | 634 | 2121
58 | --  | 654 | --
60 | --  | 698 | --
64 | --  | 800 | --

HBW: 10 mm tungsten-carbide
ball, 3000 kgf test force.
HV30: Vickers, 30 kgf.
UTS = estimated tensile strength.
-- means not given by the source.
Do not extrapolate these values
or substitute them for testing.

Source: Uddeholm, Heat Treatment
of Tool Steels, p.18 (2017).
"""
    raise ValueError("Unknown reference table")
