# Panel and enclosure mount (fixed 35 degrees)

Design only, 7 December 2026. **Nothing here is built or tested.** Sizes marked ~ were
measured from a photo (about +/-5 mm) or are assumed. The geometry below was worked out on
paper for a **1 in (OD ~33.7 mm) pipe**; the pin positions do not change with pipe
diameter, but plate widths and U-bolts do. Dry-fit before final drilling.

## Facts read from the parts

**Panel: WAAREE WS-10/12V** (label photo, 7 Dec)
| Item | Value |
|---|---|
| Pmax | 10.0 W |
| Voc / Isc | 21.07 V / 0.63 A |
| Vmp / Imp | 17.03 V / 0.59 A |
| Size, weight | 300 x 350 mm (thickness not readable), 1.35 kg |
| Max series fuse, system voltage | 5 A, 600 V DC |

- Voc 21.07 V is under the Solar Power Manager's 24 V limit. On a cold clear dawn Voc
  rises about 5 % (~22.3 V, calculated, not measured). Never put two panels in series.
- Aluminium frame, **4 slotted holes**: two on each of the two **300 mm** sides.
  - Slot ~12 x 6 mm: fits **M5**, not M6.
  - Two slots on one side are ~140-145 mm apart; the two rows are ~320 mm apart
    (~15 mm in from each short edge).
  - The junction box (Sun Connect) is on the back, about halfway along the 350 mm
    direction, ~50 x 50 mm, to one side of the middle line. A spine along the middle clears
    it by ~45 mm. Measure its height before drilling.
- Check before buying: push an M5 bolt through a slot and confirm a nut and washer
  reach the other side of the lip.

**Main enclosure** (Robu, IP65 ABS, screw mount): 240 x 120 x 75 mm **outer**, ears at the
two ends. Ear hole spacing and inner size not published: measure. The drawings assume
230 x 110 x 68 mm inner, plausible but not confirmed.

**VEML7700 enclosure** (Probots PRO6238, IP65, clear lid, brass inserts): 75 x 50 x 30 mm,
mounting ears, no glands included. Ear spacing: measure.

## Decisions
1. **Fixed 35 degrees** (Indore ~22.7 N; winter favours latitude + ~15). Rigid triangle of
   three bolted pins: no adjusting. To change the angle later, drill a new strut.
2. **Aluminium** for brackets, **SS304 bolts**, U-bolts galvanised or stainless, rubber
   between plates and pipe. GI flat bar is an acceptable substitute: paint every cut edge
   with cold-galvanising spray and keep rubber between steel and the panel frame.
3. Panel faces **true south** (pole shadow points north at solar noon, ~12:20 IST in
   mid-December).
4. **The panel hangs from its high (north) edge on the pole's SOUTH face.** A pivot in the
   middle of the panel over the pole does not work: the spine runs into the pole plate.
5. **VEML7700 sits level on a shelf above the pole top, on the north side.** It reads
   horizontal light and its shadow never reaches the panel.
6. Main enclosure on the **north** face, glands on the bottom face (4: panel, soil,
   BME280, VEML7700), drip loop on each cable.

## Side view (1 in pipe, mm; z = 0 at pipe top, up is positive; south to the right)

```
            VEML shelf (z +105, north of plate)
 north      |  plate top z +150
   <--      | [ear1]=P  z +60   spine goes south and DOWN at 35 deg -->  panel (350 mm)
            |   |                                      |
 pipe top --+---|----------------------------------    |  S (spine pin, 350 mm from P)
   U-bolt  -30  |                                      |
   U-bolt  -130 |       strut 291 mm, nearly level     |
            | [ear2]=Q  z -190  <-----------------------+
            |  plate bottom z -230
```
Plate sits on the pole's south face. Main box bar is on the north face, starting about
z -300, so the two never share a U-bolt height problem (they are on opposite sides).

Pin geometry (tilt 35 degrees): P to Q 250 mm straight down; P to S 350 mm along the
spine; **Q to S (strut, hole to hole) = 291 mm**. The panel's high edge starts ~30 mm
along the spine from P.

## Cut list (1 in pipe)

| # | Part | Material | Size | Qty | Holes |
|---|---|---|---|---|---|
| 1 | Cross bar | Al flat 25 x 3 | 250 | 2 | 2 ovals 5.5 x 8 (long way along bar) at +/-71 from centre; 2 round 5.5 at +/-8 from centre, on the bar's centreline |
| 2 | Spine | Al angle 40 x 40 x 3 | 410 | 1 | Flange A (lies on cross bars): 4 x 5.5, at 57 and 377 from the **high end**, each pair +/-8 either side of the flange's centreline. Flange B (stands up, away from the panel): 6.5 at 12 mm from the high end (**P**) and at 362 mm from it (**S**), both 20 mm from the free edge |
| 3 | Strut | Al flat 25 x 3 | 320 | 1 | 2 x 6.5, 14.5 from each end, **291 mm centre to centre** |
| 4 | Ear | Al angle 40 x 40 x 3 | 40 (axis vertical) | 2 | Mounting flange: 2 x 5.5 countersunk, 20 apart. Standing flange: 6.5 at 30 mm out from the plate face, centred |
| 5 | Head plate | Al flat 63 x 5 (width = U-bolt leg spacing + ~25) | 380 | 1 | U-bolts: 4 x 8.5 at 180 and 280 from the top, at +/- half the U-bolt's leg spacing. Ear 1: 2 csk 5.5 at 80 and 100 from the top. Ear 2: 2 csk 5.5 at 330 and 350 from the top, 3 mm west of ear 1. VEML angle: 2 x 5.5 at 25 from the top, +/-20 |
| 6 | VEML shelf | Al angle 40 x 40 x 3 | 120 (axis east-west) | 1 | Vertical flange: 2 x 5.5 (to plate). Horizontal flange: box ear holes, mark from the real box (M3) |
| 7 | Box bar | Al flat 63 x 5 | 400 | 1 | U-bolts: 4 x 8.5, 20 mm in from each end. Box ears: 2 countersunk M4 from the back, mark from the real box |
| 8 | Rubber | EPDM or neoprene 3 mm | 63 x 230 and 63 x 400 | 1 each | Pierce for U-bolts |

Metal to buy: ~1 m flat 25 x 3, ~1 m angle 40 x 40 x 3, ~1 m flat 63 x 5.

Where the plate is above the pipe top, nuts can go on either face. Where it sits on the
pipe (ear 2 and the box bar), **countersunk screws from the pipe side, nuts on the ear
side**, so nothing sits between the plate and the pipe.

East-west stack at each pin (west to east): at P ear 1, then spine flange; at S strut,
then spine flange; at Q ear 2, then strut. That is why ear 2 sits 3 mm west of ear 1. If
a gap shows, add an M6 washer.

## Hardware
| Part | Qty | Note |
|---|---|---|
| SS304 M5 x 16 bolts + nyloc nuts | 16 | 4 panel slots, 8 spine joints, 4 ears (countersunk) |
| SS M5 **penny washers, OD ~20 mm** | 4 | under the lip: a plain M5 washer (OD 10) falls into a 12 mm slot |
| SS M5 flat washers | ~16 | |
| SS304 M6 x 20 bolts + nyloc | 3 | pins P, S, Q (+ 6 M6 washers) |
| SS M5 x 16 bolts + nyloc | 2 | VEML shelf to plate |
| SS M4 x 16 countersunk + nyloc | 2 | main box ears |
| SS M3 x 12 + nyloc | 2 | VEML box ears |
| U-bolts, M8, for the pipe OD, SS or galvanised | 4 | 2 for the head plate, 2 for the box bar |
| PG9 glands | 4 + 1 | PDF lists 1 |
| Pipe end cap, UV cable ties, anti-seize, neutral-cure silicone | | silicone only for gland threads |
| HSS drills 5.5 / 6.5 / 8.5 mm, countersink, files, hacksaw, phone angle app | | |

## Build order
1. Measure the pipe OD and the U-bolt leg spacing; confirm the slot access with one bolt.
2. Cut and drill everything; deburr. Mark every part so the holes are not mixed up.
3. Bolt cross bars to the panel slots (penny washers under the lip), then the spine to the
   cross bars. Check the junction box clears the spine.
4. Fit ears to the plate. Pin the spine to ear 1 (P), the strut to the spine (S) and to
   ear 2 (Q).
5. Lay the plate against a pipe and check the panel reads **35 degrees +/-2** with a phone
   on the glass. If it is off by more, file one strut hole into a short slot.
6. Fit VEML shelf, box bar, enclosures, cables.
7. Bench-test power, then install. Mark a line across each U-bolt and the pipe with a paint
   pen to spot slipping. Tighten the U-bolts firmly: they also resist twisting.

3D view of this design: [diagrams/mount-3d.html](diagrams/mount-3d.html) (open in a normal
browser with internet). Click a part for its size and holes; "Spread parts" shows how it
goes together.

## Open
- Pipe outer diameter (U-bolts, plate width).
- Nut clearance at the two spine joints: the nut or bolt head on the panel side of a cross
  bar has only the gap to the back sheet (unknown, a few mm). If under ~6 mm, use
  countersunk M5 screws there.
- Ear spacing on both boxes; slot access check.
- Junction-box height on the real panel.
- The 3D and layout drawings still use an assumed 397 x 280 mm panel: update
  `design_data.py` to 350 x 300 and regenerate.
- Pole base strength (concrete collar) is a separate recommendation in design.md. Rough
  estimate, not a calculation to rely on: wind on the panel at ~120 km/h is about 10 kgf,
  acting about 0.2 m from the clamps.
