"""On-device usage and calculation assumptions."""


def help_text():
    return """=== LATHECALC / 3.0 ===

=== ABBREVIATIONS GLOSSARY ===
Vc/SFM: Cutting Speed
DOC   : Depth of Cut
LEN   : Length of Cut
DIAM  : Cutting Diameter
FEED  : Tool travel/revolution
RPM   : Spindle Revolutions/Min
TOOL  : Active Tool Profile
SYS   : Hobby/Industrial Profile
PROC  : Machining Process
PASS  : Roughing vs Finishing
Ra    : Surface Roughness Avg.
PWR   : Est. Motor Power
EFF   : Motor Efficiency

=== DETAILED USAGE GUIDE ===

1. NAVIGATION:
   Use UP and DOWN buttons to
   move the amber highlight.
   Lists wrap at either end.

2. TOGGLES & BUMPING:
   LEFT/RIGHT changes selectors.
   CATEGORY and MATERIAL are on
   the main screen. L/R cycles
   categories or their 5 grades.
   A new category selects grade 1.
   OK opens full US/EU/GER names,
   density and source conditions.
   Changing setup replaces Vc
   with a sourced starting value
   or 0 (manual Vc required).
   Feed stays as entered.
   Check the tool maker data.
   Most numeric fields support
   LEFT/RIGHT adjustment.
   Motor power requires CENTER
   and keyboard entry instead.

3. UNITS:
   Unit changes convert values
   to preserve physical sizes.
   Main UNIT controls the main
   calculator and most toolbox
   calculators. Threading,
   Three-wire and Converter each
   have independent unit selectors.
   Check the units on that screen.
   Metric threads use pitch in mm;
   Unified threads use threads
   per inch (TPI).

4. MANUAL ENTRY:
   To enter a number, place the
   cursor over DIAM, LEN, Vc,
   FEED, or DOC. Press CENTER
   for the on-screen keyboard.
   Enter decimals: 0.5, not 1/2.
   Values outside a field's limits
   are clamped to those limits.
   Invalid text leaves the old
   value unchanged and shows an
   error. Check the
   displayed value after entry.
   For drilling, D-DIA means
   drill diameter, not stock size.

5. APPLY DOC PRESET:
   Press CENTER on this option
   to manually apply the app's
   generic radial DOC preset.
   It is not a maximum.
   Enabling AUTO DOC in Options
   applies the preset immediately,
   then updates it on setup/tool
   changes. This can replace a
   manually entered depth.
   SEE TOOL DATA means no preset
   is available; DOC stays as set.

6. RESULTS & COMPACT SCREENS:
   Select the Return row, then
   LEFT/RIGHT pages results.
   On the main screen select
   Help, then LEFT/RIGHT for
   extra readings and warnings.

7. TIME ESTIMATOR:
   Enter the cut Length (LEN)
   as actual feed travel. Time
   assumes constant RPM/feed;
   excludes returns and setup.

8. TOOL MANAGER:
   Create custom tool profiles
   with unique nose radii for
   HSS and Carbide tools.

9. SHOP TOOLBOX:
   [CHARTS & REFS]
   Quick reference tables for
   cutting-data selection, taps,
   drills, fits, surface finish
   and hardness.
   RPM chart compares the five
   grades in the main category.
   N/A means no verified preset.

   [CALCULATORS]
   - Taper: Compound angles.
   - Threading: Infeed depths.
   - Convert: mm/in/fractions.
   - 3-Wire: Basic over-wire size.
   - Stock Wgt: Material mass.
   - Spd/Feed: RPM and feed/min.
   - Gears: Threading trains.
   - Bolt Circle: X/Y coords.

   - Drill Pt: Tip depth calc.
   - Tap Drill: Hole size calc.
   - Arc/Chord: Circle math.
   - Triangle: Solve right
     triangles automatically.

   [MANAGEMENT]
   App Settings,
   and Custom Tool Profiles.

10. MACHINE OPTIONS:
   SYS selects separate Hobby
   and Industrial RPM/power limits.
   Feed limit and efficiency are
   shared between these profiles.
   Main RPM is capped at MAX RPM;
   feed rate and cut time use the
   capped RPM. MAX FEED and motor
   power limits only show warnings:
   they do not reduce speed/feed.
   Speeds & Feeds in the toolbox
   shows uncapped theoretical RPM
   and feed/min = RPM * feed/rev.

11. SAVING & RECOVERY:
   Edits save after a short pause.
   SAVE FAILED: pending edits are
   not saved. Check storage; the
   app retries while idle.
   Pending edits can survive an
   app reopen in the same session.
   They are only in memory until
   saved: reboot or power loss
   discards those unsaved changes.
   SETTINGS RECOVERED: a backup
   setup was loaded. Review it;
   it may predate your last edits.
   SETTINGS RESET: saved settings
   could not be loaded; defaults
   are in use. Review your setup.

=== CALCULATION ASSUMPTIONS ===

Power: turning/boring only.
Uses speed after RPM limiting.
Only CuSn12-C has a sourced
force model. Other grades show
N/A; no category Kc is assumed.
CuSn12 uses chip thickness;
see Cutting Speed Guide for
its assumptions and N/A range.
Motor power = cutting power /
efficiency. HP is mechanical HP.

Ra: approximate circular-nose
model for turning/boring, feed
no greater than nose radius.
Not measured surface finish.
N/A means unsupported geometry.

Threads: external 60 deg basic
geometry, not inspection limits.
Minor/infeed use an ISO metric
rounded-root reference model,
also in Unified mode; not a
thread-class specification.
REF INFEED is compound travel
at 29.5 degrees from radial,
not straight radial depth.
Actual root, fit and tool
determine depth.
No universal pass recommendation.

Three-wire: basic pitch diameter
from nominal diameter; no fit,
helix or measuring-force correction.
Use certified wire size for
precision inspection.

Converter: decimal input only.
Fraction output is rounded to
the nearest 1/64 inch, then
reduced. It is not an exact
fraction of every input value.

Tap drill: D minus pitch estimate
for cutting taps, not forming taps.
Stock mass: solid cylinder with
approximate material density.
Gears: single-start threads;
check displayed lead error and
physical mounting/clearances.
"""
