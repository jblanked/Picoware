"""Sourced shop guidance; no unsourced universal cutting-data tables.

Reviewed 2026-12-01. URLs identify the underlying technical references, not
application authorship credits. Numeric reference tables live separately.
"""


def guide_text(mode):
    if mode == "CHART":
        # Seco's material/grade/application selection guidance:
        # https://www.secotools.com/article/a_guide_to_turning_grades__materials_and_solutions?language=en
        # Sandvik's turning equations:
        # https://cdn.sandvik.coromant.com/files/sitecollectiondocuments/services/metal-cutting-e-learning/formulas-and-definitions/formulas-and-deinitions-for-turning-metric-enu.pdf
        return """--- CUTTING SPEED SELECTION ---

Choose Vc from the tool maker's
data for the actual alloy,
hardness, tool grade/geometry,
operation and cutting conditions.

HSS and carbide are broad tool
families, not one cutting grade.
'Hobby' and 'industrial' do not
define universal cutting speeds.

CATEGORY and MATERIAL select
one of 60 named grades. Press
OK for US/EU names, density
and cutting-data conditions.
Sourced Vc presets are starting
values. Missing data sets Vc=0;
enter the actual tool data.
Feed stays as entered.
Other materials have no power
model: estimated power is N/A.

--- SPEED AND RPM ---
D = cutting diameter
n = spindle RPM

Metric: D in mm, Vc in m/min
n = 1000 * Vc / (pi * D)

Inch: D in in, Vc in ft/min
n = 12 * Vc / (pi * D)

1 ft/min = 0.3048 m/min
Use the actual RPM after the
machine speed limit is applied.

Source: Seco turning selection;
Sandvik turning formulas.

--- CuSn12 ZINNBRONZE ---
Cast tin bronze CuSn12-C,
CC483K (not CuSn12Ni2-C).
Density: 8.72 g/cm3 at 20 C.

Turning preset, both profiles:
Carbide 150 m/min: lower end
of PVD-TiAlN range 150-300.
HSS 45 m/min: derived estimate
for HS6-5-2, h=0.32 mm and
0.4 mm wear criterion.
No finishing-speed increase.
Parting speed factors:
HSS 0.5; carbide 0.6.
Chamfer/face/bore require
manual Vc from tool data.
Drill presets: HSS 70 m/min;
uncoated carbide 100 m/min.
Feed is user-entered; DOC
presets are generic. Check and
reduce speed for cast skin.

Power: kc = 600 * h^(-0.35)
in N/mm2; h in mm.
Assumes 90 deg entering angle
so chip thickness h = feed.
Source test: carbide, DOC
1.25 mm, feed 0.05-0.30 mm/r.
Other depths/tools are only
estimates; power shows N/A
outside this feed interval.

Sources: Kupferinstitut
CuSn12-C datasheet (2005);
Kupferverband i.18 (2024),
pp. 20, 57-59 and 65.
"""
    if mode == "KNURL":
        # Dorian, Knurling Tools (2015), pp. H-12--H-14:
        # https://www.doriantool.com/wp-content/uploads/SEC-H-KNURLING-2015.pdf
        return """--- KNURLING REFERENCE ---

CIRCULAR PITCH CONVERSION
Pitch mm | Teeth/inch
1.2      | 21.167
0.8      | 31.750
0.5      | 50.800

TPI = 25.4 / circular pitch mm
These are conversions, not
interchangeable wheel sizes.
Diametral pitch is different:
teeth per inch of diameter.

--- BLANK PREPARATION ---
Form knurling displaces metal;
cut knurling removes material.
Form-knurl diameter growth
varies with material, pitch,
pattern and penetration.

Use the wheel maker's growth
and tracking data. There is no
universal pitch/3 allowance.

For straight circular-pitch
knurls, an initial tracking
estimate is circumference =
a whole number of pitches:
D = tooth count * pitch / pi.
Use transverse pitch for angled
patterns, not normal pitch.

Check the finished diameter
and tracking on a trial piece.

Source: Dorian Knurling Tools,
2015, H-12 to H-14.
"""
    if mode == "FITS":
        # MISUMI, dimensional tolerance/fits (JIS B 0401 excerpt), pp. 1--2.
        # https://th.misumi-ec.com/th/pdf/tech/mold/09_mo1513.pdf
        return """--- HOLE / SHAFT FITS ---

H7 hole-basis examples:
H7/g6 : Clearance
H7/h6 : Clearance (min. zero)
H7/k6 : Transition
H7/p6 : Usually interference
H7/s6 : Interference

Uppercase = hole tolerance.
Lowercase = shaft tolerance.
Number = tolerance grade;
it is not a fixed allowance.

These are usual classifications.
Check ISO 286 limits at the
specified nominal diameter;
size ranges can change the fit.

Min clearance = smallest hole
minus largest shaft.
Max clearance = largest hole
minus smallest shaft.
Negative clearance means
interference.

Fit code alone does not specify
assembly force, heating, or a
suitable bearing arrangement.

Source: MISUMI fit-selection
and dimensional-tolerance data.
"""
    raise ValueError("Unknown reference guide")
