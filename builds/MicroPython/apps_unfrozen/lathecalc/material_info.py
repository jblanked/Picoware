"""Material details, generated only when requested from a material selector."""

from lathecalc.materials import MATERIALS
from lathecalc.constants import WORK_NAMES

_SOURCES = (
    "thyssenkrupp Aerospace alloy density table; AA / EN AW alloy numbers.",
    "Deutsches Kupferinstitut i.5 (2007), comparative alloy/property table.",
    "SIJ unalloyed steel selector; Kanat 1215; KIPP 1.0718. Carbon steel density is nominal 7.85; leaded 12L14 uses 7.9.",
    "thyssenkrupp Materials stainless datasheets; AGST 1.4021. Density at room temperature.",
    "Roeth-Guss density table; Calta cast-iron cross-reference. US classes are approximate strength comparisons.",
    "Ensinger: TECAFORM AH, TECAMID 6/66, TECAFLON PTFE, TECAPEEK natural. Unfilled stock shapes only; fillers change density.",
    "Zapp Grade 1-4; BIBUS Grade 5; HWN Grade 9 datasheets. Check annealed vs heat-treated condition for cutting data.",
    "MECU supply catalogue (2021), copper properties; KME bars/profiles alloy cross-references.",
    "SIJ unalloyed steel selector. Nominal carbon steel density 7.85. Cutting values only for unhardened material.",
    "Einsal O1; Uddeholm Rigor/Sverker 21; HSM H13; SIJ SIMOLD 2738. Density is nominal; heat treatment changes machinability.",
    "Special Metals nickel handbook; ATI 718; BIBUS C-276 datasheets. Cutting data require the actual heat-treatment condition.",
    "Kupferinstitut cast-bronze datasheets; KEMPER CuSn8. Cast UNS equivalents are approximate; check composition and casting method.",
)

_RECIPES = (
    "No verified Vc preset for this grade. Enter Vc using the actual tool maker's cutting data.",
    "LittleMachineShop turning table: lower end of the listed US grade/family range, converted from SFM. Source conditions: feed 0.1016 mm/rev, radial DOC 1.016 mm, tool life 180 min. Not for hardened material. EN comparisons require confirmation against the actual stock.",
    "Uddeholm Rigor (A2): soft annealed. Carbide rough turning 110 m/min, feed 0.2-0.4 mm/rev, DOC 2-4 mm. Carbide fine turning 160 m/min. HSS fine turning 18 m/min, feed 0.05-0.3, DOC 0.5-3 mm. Equivalent-grade estimate; check tool grade.",
    "Uddeholm Sverker 21 (D2): soft annealed about 210 HB. Carbide rough turning 100, fine turning 150 m/min. HSS fine turning 12 m/min. Tool grade, feed and DOC must follow the source sheet; equivalent-grade estimate.",
    "Uddeholm Impax Supreme: prehardened about 310 HB. Carbide rough turning 120, fine turning 170 m/min. HSS fine turning 15 m/min. This is P20 modified with nickel, not plain P20. Equivalent-grade estimate.",
    "Kupferverband i.18 (2024): CuSn12-C. HSS 45 m/min is derived for HS6-5-2, chip thickness 0.32 mm, wear limit 0.4 mm. Carbide 150 m/min assumes PVD-TiAlN. Parting uses HSS x0.5 / carbide x0.6. Drill: HSS 70; uncoated carbide 100 m/min. See Cutting Speed Guide for force model.",
)


def material_text(category, grade):
    m = MATERIALS[category][grade]
    return "\n".join((
        "{} / {} of 5".format(WORK_NAMES[category], grade + 1),
        m[0], "", "US: " + m[1], "EU / GER: " + m[2], "",
        "Density: {:.4g} g/cm3 (nominal)".format(m[3]), "",
        "US/EN names are cross-references, not a guarantee of interchangeable specifications. Compare the material certificate, condition and product standard.", "",
        "TURNING Vc / m/min",
        "HSS: " + ("{:.6g}".format(m[4]) if m[4] else "MANUAL"),
        "Carbide: " + ("{:.6g}".format(m[5]) if m[5] else "MANUAL"),
        _RECIPES[m[6]], "",
        "Presets apply to TURN only, except the stated CuSn12 parting/drilling cases. Uddeholm HSS values apply to FINISH only. No generic finishing-speed or machine-profile multiplier. Vc=0 means enter tool data; feed stays as entered.", "",
        "PROPERTY SOURCES", _SOURCES[category],
    ))
