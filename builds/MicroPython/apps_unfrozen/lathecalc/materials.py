"""Common machining grades and sourced nominal properties."""

# Common machining grades, nominal density g/cm3 and sourced turning speeds.
#
# Reviewed 2026-12-01. Five representative stocked grades per category, not a
# statistical sales ranking. US/EN cross-references are comparisons, not purchase
# substitutions. No generic force coefficient is inferred from a category.
#
# Record: short label, US, EU/GER, density, HSS Vc, carbide Vc, recipe id.
# Vc is m/min; zero means no validated preset. See material_info for scope.
#
# Density/designation sources:
# AL: https://www.thyssenkrupp-aerospace.com/en/materials/aluminium-plate/alloy-density-offerings
# BR: https://kupfer.de/wp-content/uploads/2019/09/i5.pdf (table, p.30)
# ST: https://steelselector.sij.si/html/unalloyed_steels.html
#     https://steelselector.sij.si/data/pdf/C45.pdf
#     https://www.kanatcelik.com/en/1215
#     https://www.kippusa.com/en-us/1-0718-free-cutting-steel
# SS: https://www.thyssenkrupp-materials.co.uk/properties-of-stainless-steel
#     https://www.agst.de/4021?lang=en
# CI: https://www.roeth-guss.de/en/blog/dichte-von-gusseisen/
#     https://www.bronz-calta.cz/en/products/materials-and-norms/cast-iron
# PL: Ensinger TECAFORM AH, TECAMID 6/66, TECAFLON PTFE, TECAPEEK natural
#     https://www.ensingerplastics.com/en/shapes/tecapeek-natural
#     https://www.ensingerplastics.com/en-gb/shapes/tecaflon-ptfe-natural
#     https://www.ensingerplastics.com/-/media/ensinger/files/document-teaser-files/brochures/shapes/aerospace-shapes-en.pdf?rev=-1
# TI: https://www.zapp.com/fileadmin/_documents/Downloads/materials/high_performance_alloys/en/Titanium-Grade-1-4_Datasheet.pdf
#     https://hwn-titan.com/wp-content/uploads/datenblatt-titan-grade-9.pdf
#     https://www.bibusmetals.com.ua/fileadmin/materials/PDF/catalogs_new_2013/titan/Titan_Grade_5_RU_EN.pdf
# CU: https://www.kme.com/fileadmin/DOWNLOADCENTER/COPPER%20DIVISON/BARS___PROFILES/KME_Mansfeld_GmbH_Stangen_und_Profile_DE_2020.pdf
#     https://www.mecu.de/wp-content/uploads/MECU_Lieferprogramm_2021_Digital.pdf (pp.46-47)
# TS: https://einsal.com/en/materials/material-database/material/pdf/1.2510
#     https://www.uddeholm.com/app/uploads/sites/241/2024/05/Tech-Uddeholm-Rigor-EN.pdf
#     https://www.uddeholm.com/app/uploads/sites/241/2024/05/Tech-Uddeholm-Sverker-21-EN.pdf
#     https://www.hsm-stahl.de/werkstoff/12344/
#     https://cms.sij.si/storage/196/SIMOLD-2738_Acroni.pdf
# NI: https://www.specialmetals.com/documents/nickel-alloy-handbook.pdf
#     https://www.atimaterials.com/products/Pages/ati-718.aspx
#     https://bibus-pim-production-storage.sos-ch-dk-2.exoscale-cdn.com/media/filer_public/b5/87/b5879e3c-a913-44b4-ac15-33dab677e8f2/bibus-metals-datasheet-alloy_c276.pdf
# BZ: https://kupfer.de/wp-content/uploads/2019/11/CuSn12-C.pdf
#     https://kupfer.de/wp-content/uploads/2019/11/CuSn7Zn4Pb7-C.pdf
#     https://kupfer.de/wp-content/uploads/2019/11/CuSn5Zn5Pb5-C_2009.pdf
#     https://kupfer.de/wp-content/uploads/2019/11/CuAl10Fe5Ni5-C.pdf
#     https://www.kemper-group.com/en-en/rolled-products/alloys/cusn8/
#
# Cutting sources (lower end of TURNING range; no finishing/machine multiplier):
# 1: https://littlemachineshop.com/pages/cutting-speeds
#    SFM * 0.3048. Feed .004 in/rev, DOC .040 in, tool life 180 min.
# 2: https://www.uddeholm.com/app/uploads/sites/234/2024/05/C_D_Rigor-EN.pdf
# 3: https://www.uddeholm.com/app/uploads/sites/241/2024/05/Tech-Uddeholm-Sverker-21-EN.pdf
# 4: https://www.uddeholm.com/app/uploads/sites/241/2024/05/C_D_Impax-Sup-EN.pdf
# 5: https://kupfer.de/wp-content/uploads/2024/05/i18-2024.pdf
#    CuSn12: tables 1,15,16,20; see cutting guide for derived HSS estimate.

# Stable ordering: persisted indices. Append categories/grades only via migration.
MATERIALS = (
    ( # Aluminium: matched AA / EN AW alloy numbers; temper is part of selection.
        ("6061-T6", "AA 6061-T6", "EN AW-6061 T6", 2.71, 152.4, 859.536, 1),
        ("6082-T6", "AA 6082-T6", "EN AW-6082 T6", 2.71, 152.4, 859.536, 1),
        ("2024-T351", "AA 2024-T351", "EN AW-2024 T351", 2.77, 0, 0, 0),
        ("7075-T6", "AA 7075-T6", "EN AW-7075 T6", 2.80, 152.4, 859.536, 1),
        ("6063-T6", "AA 6063-T6", "EN AW-6063 T6", 2.69, 152.4, 859.536, 1),
    ),
    ( # Brass; DKI comparative UNS table. Densities belong to the EN alloy.
        ("CuZn36Pb3", "C36000 (comparison)", "CuZn36Pb3 / CW603N", 8.5, 91.44, 356.616, 1),
        ("CuZn39Pb3", "C38500 (comparison)", "CuZn39Pb3 / CW614N", 8.5, 0, 0, 0),
        ("CuZn30", "C26000 (comparison)", "CuZn30 / CW505L", 8.5, 0, 0, 0),
        ("CuZn40", "C28000 (comparison)", "CuZn40 / CW509L", 8.4, 0, 0, 0),
        ("CuZn39Sn1", "C46400 (comparison)", "CuZn39Sn1 / CW719R", 8.4, 0, 0, 0),
    ),
    ( # Carbon steel density is nominal 7.85, not a batch measurement.
        ("C15 / 1015", "SAE 1015 (comparison)", "C15 / 1.0401", 7.85, 38.1, 243.84, 1),
        ("C10 / 1010", "SAE 1010 (comparison)", "C10 / 1.0301", 7.85, 38.1, 243.84, 1),
        ("C22 / 1020", "SAE 1020 (comparison)", "C22 / 1.0402", 7.85, 38.1, 243.84, 1),
        ("1215", "SAE 1215 (comparison)", "11SMn37 / 1.0736", 7.85, 82.296, 249.936, 1),
        ("12L14", "SAE 12L14 (comparison)", "11SMnPb30 / 1.0718", 7.9, 60.96, 243.84, 1),
    ),
    (
        ("303", "AISI 303 (comparison)", "X8CrNiS18-9 / 1.4305", 8.03, 0, 0, 0),
        ("304", "AISI 304 (comparison)", "X5CrNi18-10 / 1.4301", 8.0, 35.052, 173.736, 1),
        ("316", "AISI 316 (comparison)", "X5CrNiMo17-12-2 / 1.4401", 8.0, 0, 0, 0),
        ("420", "AISI 420 (comparison)", "X20Cr13 / 1.4021", 7.7, 0, 0, 0),
        ("430", "AISI 430 (comparison)", "X6Cr17 / 1.4016", 7.7, 0, 0, 0),
    ),
    ( # ASTM/EN cast-iron strength classes are NOT exact equivalents.
        ("GJL-150", "ASTM A48 Class 20 (approx)", "EN-GJL-150 / GG15", 7.10, 0, 0, 0),
        ("GJL-200", "ASTM A48 Class 30 (approx)", "EN-GJL-200 / GG20", 7.15, 0, 0, 0),
        ("GJL-250", "ASTM A48 Class 35 (approx)", "EN-GJL-250 / GG25", 7.20, 0, 0, 0),
        ("GJS-400-15", "ASTM A536 60-40-18 (approx)", "EN-GJS-400-15 / GGG40", 7.10, 0, 0, 0),
        ("GJS-500-7", "ASTM A536 70-50-05 (approx)", "EN-GJS-500-7 / GGG50", 7.20, 0, 0, 0),
    ),
    ( # Unfilled, natural stock shapes; names designate polymers, not metal grades.
        ("POM-C", "Acetal copolymer", "POM-C / Polyoxymethylen", 1.41, 0, 0, 0),
        ("PA6", "Nylon 6", "PA6 / Polyamid 6", 1.14, 0, 0, 0),
        ("PA66", "Nylon 6/6", "PA66 / Polyamid 66", 1.15, 0, 0, 0),
        ("PTFE", "PTFE", "PTFE / Polytetrafluorethylen", 2.15, 0, 0, 0),
        ("PEEK", "PEEK", "PEEK / Polyetheretherketon", 1.31, 0, 0, 0),
    ),
    (
        ("Ti Grade 1", "Grade 1 / UNS R50250", "Ti1 / 3.7025", 4.51, 0, 0, 0),
        ("Ti Grade 2", "Grade 2 / UNS R50400", "Ti2 / 3.7035", 4.51, 0, 0, 0),
        ("Ti Grade 4", "Grade 4 / UNS R50700", "Ti4 / 3.7065", 4.51, 0, 0, 0),
        ("Ti Grade 5", "Grade 5 / UNS R56400", "Ti6Al4V / 3.7165", 4.43, 0, 0, 0),
        ("Ti Grade 9", "Grade 9 / UNS R56320", "Ti3Al2.5V / 3.7195", 4.48, 0, 0, 0),
    ),
    (
        ("Cu-ETP", "UNS C11000", "Cu-ETP / CW004A", 8.90, 0, 0, 0),
        ("Cu-OFE", "UNS C10100", "Cu-OFE / CW009A", 8.94, 0, 0, 0),
        ("Cu-OF", "UNS C10200", "Cu-OF / CW008A", 8.94, 0, 0, 0),
        ("Cu-DHP", "UNS C12200", "Cu-DHP / CW024A", 8.90, 0, 0, 0),
        ("CuTeP", "UNS C14500", "CuTeP / CW118C", 8.90, 0, 0, 0),
    ),
    (
        ("C45 / 1045", "SAE 1045 (comparison)", "C45 / 1.0503", 7.85, 16.764, 204.216, 1),
        ("C55 / 1055", "SAE 1055 (comparison)", "C55 / 1.0535", 7.85, 0, 0, 0),
        ("C60 / 1060", "SAE 1060 (comparison)", "C60 / 1.0601", 7.85, 0, 0, 0),
        ("C67S / 1070", "SAE 1070 (comparison)", "C67S / 1.1231", 7.85, 0, 0, 0),
        ("C75S / 1075", "SAE 1075 (comparison)", "C75S / 1.1248", 7.85, 0, 0, 0),
    ),
    (
        ("O1 / 1.2510", "AISI O1 (comparison)", "100MnCrW4 / 1.2510", 7.85, 38.1, 179.832, 1),
        ("A2 / 1.2363", "AISI A2 (comparison)", "X100CrMoV5 / 1.2363", 7.75, 18, 110, 2),
        ("D2 / 1.2379", "AISI D2 (comparison)", "X153CrMoV12 / 1.2379", 7.70, 12, 100, 3),
        ("H13 / 1.2344", "AISI H13 (comparison)", "X40CrMoV5-1 / 1.2344", 7.74, 0, 0, 0),
        ("P20+Ni", "P20 modified (not plain P20)", "40CrMnNiMo8-6-4 / 1.2738", 7.83, 15, 120, 4),
    ),
    (
        ("Alloy 600", "UNS N06600 / Alloy 600", "NiCr15Fe / 2.4816", 8.47, 0, 0, 0),
        ("Alloy 625", "UNS N06625 / Alloy 625", "NiCr22Mo9Nb / 2.4856", 8.44, 0, 0, 0),
        ("Alloy 718", "UNS N07718 / Alloy 718", "NiCr19Fe19Nb5Mo3 / 2.4668", 8.19, 0, 0, 0),
        ("C-276", "UNS N10276 / C-276", "NiMo16Cr15W / 2.4819", 8.89, 0, 0, 0),
        ("X-750", "UNS N07750 / X-750", "NiCr15Fe7TiAl / 2.4669", 8.28, 0, 0, 0),
    ),
    (
        ("CuSn12", "UNS C90800 (approx)", "CuSn12-C / CC483K / Zinnbronze", 8.72, 45, 150, 5),
        ("RG7", "UNS C93200 (approx)", "CuSn7Zn4Pb7-C / CC493K", 8.83, 0, 0, 0),
        ("RG5", "UNS C83600 (approx)", "CuSn5Zn5Pb5-C / CC491K", 8.74, 0, 0, 0),
        ("Al bronze", "UNS C95500 (approx)", "CuAl10Fe5Ni5-C / CC333G", 7.6, 0, 0, 0),
        ("CuSn8", "UNS C52100", "CuSn8 / CW453K / Zinnbronze", 8.8, 0, 0, 0),
    ),
)
