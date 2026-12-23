# Panel and enclosure mount (fixed 35 degrees)

Design only, 7 December 2026. **Nothing here is built or tested.** Sizes marked ~ were
measured from a photo (about +/-5 mm) or are assumed. The geometry below was worked out on
paper, updated 9 Dec for the owner's pipe: **3.8 in circumference = OD 30.7 mm** (the owner
also quoted 2 cm, which does not agree with the circumference: confirm with calipers).
The pin positions, strut, spine and cross bars do not change with pipe diameter; only the
U-bolts and the plate-to-pipe offset do. Dry-fit before final drilling.

**Updated 15 Dec from the owner's own measurements:** panel 353 x 303 x 20 mm with slots 147 mm
apart; main box plate 300 x 120 x 3 mm; VEML box 60 x 120 mm. Still not built.

## Facts read from the parts

**Panel: WAAREE WS-10/12V** (label photo, 7 Dec)
| Item | Value |
|---|---|
| Pmax | 10.0 W |
| Voc / Isc | 21.07 V / 0.63 A |
| Vmp / Imp | 17.03 V / 0.59 A |
| Size, weight | **353 x 303 x 20 mm** (owner measured, 15 Dec; the label said 300 x 350), 1.35 kg |
| Max series fuse, system voltage | 5 A, 600 V DC |

- Voc 21.07 V is under the Solar Power Manager's 24 V limit. On a cold clear dawn Voc
  rises about 5 % (~22.3 V, calculated, not measured). Never put two panels in series.
- Aluminium frame, 20 mm deep, **4 slotted holes**: two on each of the two **303 mm** sides.
  - Slot **6 mm wide x 10 mm long, round ends** (owner, 15 Dec): fits **M5** (5 mm shank, 8 mm
    hex head, M5 nyloc nut 8 mm across flats), not M6. The 8 mm head
    would bear on only ~1 mm each side of a 6 mm slot, so always put the large washer (OD 15)
    under the head and under the nut.
  - On one side the slots start 73 mm and 220 mm from one end, so centres are **147 mm
    apart** and symmetrical (73 mm spare at each end). Read from the owner's numbers: confirm.
  - The two rows are ~320 mm apart (~15 mm in from each short edge), an estimate: **measure**.
  - Check whether the slots are in a thin lip or in the 20 mm side wall. In the wall, M5 x 16
    may be too short: use M5 x 20.
  - The junction box (Sun Connect) is on the back, about halfway along the 350 mm
    direction, ~50 x 50 mm, to one side of the middle line. A spine along the middle clears
    it by ~45 mm. Measure its height before drilling.
- Check before buying: push an M5 bolt through a slot and confirm a nut and washer
  reach the other side of the lip.

**Main enclosure** (Robu, IP65 ABS, screw mount): 240 x 120 x 75 mm **outer**, ears at the
two ends. Ear holes **6 mm diameter** (owner, 15 Dec) and 90 mm apart (see Open). Inner size
not published: measure. The drawings assume
230 x 110 x 68 mm inner, plausible but not confirmed.

**VEML7700 enclosure** (Probots PRO6238, IP65, clear lid, brass inserts): the datasheet says
75 x 50 x 30 mm, but the owner measured **60 x 120 mm** on 15 Dec (height not given); use the
measured size and re-measure the box. Mounting ears with **5 mm holes** (owner, 15 Dec), no
glands included. M5 needs 5.5: open each ear hole to 5.5 mm by hand with the 5.5 bit (ABS,
slow, no brass insert in the ears; check first). The owner will mark and drill the matching
5.5 mm holes on the shelf from the real box.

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

## Side view (30.7 mm pipe, mm; z = 0 at pipe top, up is positive; south to the right)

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
Plate sits on the pole's south face. The main box plate (300 mm long) is on the north face,
starting about z -300, so the two never share a U-bolt height problem (they are on opposite
sides). Its U-bolts are in the top 60 mm; the 240 mm box sits below them.

Pin geometry (tilt 35 degrees): P to Q 250 mm straight down; P to S 350 mm along the
spine; **Q to S (strut, hole to hole) = 291 mm**. The panel's high edge starts ~30 mm
along the spine from P.

## Cut list (30.7 mm pipe)

| # | Part | Material | Size | Qty | Holes |
|---|---|---|---|---|---|
| 1 | Cross bar | Al flat 25 x 3 | 250 | 2 | 2 ovals 5.5 x 10 (long way along bar) at **+/-73.5** from centre (slots 147 apart); 2 round 5.5 at +/-8 from centre, on the bar's centreline |
| 2 | Spine | Al angle 40 x 40 x 3 | 410 | 1 | Flange A (lies on cross bars): 4 x 5.5, at 57 and 57 + row spacing from the **high end** (377 if the rows are 320 apart: set from the measured spacing; the panel's 353 mm still ends inside the spine), each pair +/-8 either side of the flange's centreline. Flange B (stands up, away from the panel): 5.5 at 12 mm from the high end (**P**) and at 362 mm from it (**S**), both 20 mm from the free edge |
| 3 | Strut | Al flat 25 x 3 | 320 | 1 | 2 x 5.5, 14.5 from each end, **291 mm centre to centre** |
| 4 | Ear | Al angle 40 x 40 x 3 | 40 (axis vertical) | 2 | Mounting flange: 2 x 5.5 countersunk, 20 apart. Standing flange: 5.5 at 30 mm out from the plate face, centred |
| 5 | Head plate | Al flat 63 x 5 (width = U-bolt leg spacing + ~25; 38.7 + 25 = 64, so 63 stays) | 380 | 1 | U-bolts: 4 x 8.5 at 180 and 280 from the top, at +/-19 from the centre line (legs 38.7 apart). Ear 1: 2 csk 5.5 at 80 and 100 from the top. Ear 2: 2 csk 5.5 at 330 and 350 from the top, 3 mm west of ear 1. VEML angle: 2 x 5.5 at 25 from the top, +/-20 |
| 6 | VEML shelf | Al angle **65 x 65 x 3** (horizontal flange must be 65 or more: the box is 60 wide) | **140** (axis east-west; box is 120) | 1 | Vertical flange: 2 x 5.5 (to plate), at +/-20 from the centre. Horizontal flange: **leave undrilled**, mark the box ear holes from the real box and drill 5.5 (M5) |
| 7 | Box plate (was "box bar") | Al flat/plate **120 x 3** (125 x 3 fine) | **300** | 1 | U-bolts: 4 x 8.5, at 15 and 45 mm from the top end, each pair at +/-19 from the centre line. Box holes: **90 mm apart** (owner, 15 Dec), 2 x 5.5 countersunk from the pipe side, in the lower 240 mm (the box ear holes are 6 mm, so M5 passes): mark from the real box |
| 8 | Rubber | EPDM or neoprene 3 mm | 63 x 230 and 120 x 300 | 1 each | Pierce for U-bolts |

Metal to buy: ~1 m flat 25 x 3, ~1 m angle 40 x 40 x 3 (cuts 410, 40, 40), ~0.5 m flat
63 x 5 (cut 380), 300 mm of flat 120 x 3, 140 mm of angle 65 x 65 x 3.

The box plate's two U-bolts are only 30 mm apart (the old bar had them 360 apart), so they
resist twisting less. Tighten well and check the paint-pen marks after the first storm.

Where the plate is above the pipe top, nuts can go on either face. Where it sits on the
pipe (ear 2 and the box plate), **countersunk screws from the pipe side, nuts on the ear
side**, so nothing sits between the plate and the pipe.

East-west stack at each pin (west to east): at P ear 1, then spine flange; at S strut,
then spine flange; at Q ear 2, then strut. That is why ear 2 sits 3 mm west of ear 1. If
a gap shows, add an M5 washer.

## Hardware
**One size for every joint we make: M5, 5.5 mm hole, one washer type.** The only other holes
are the U-bolts (8.5). The main box's 6 mm ear holes take M5 as they are; the VEML box's 5 mm
ear holes are opened to 5.5 mm. If you would rather not enlarge them, use M4 there (a second
size, 2 + 2 screws and nuts).

| Part | Qty | Note |
|---|---|---|
| SS304 M5 x 16 hex bolts | 19 (buy 22) | 4 panel slots (x 20 if the slots are in the side wall), 8 spine joints, 3 pins P, S, Q, 2 VEML shelf to plate, 2 VEML box ears |
| SS304 M5 x 16 countersunk screws | 6 (buy 8) | 4 ears and 2 main box ears, from the pipe side |
| SS M5 nyloc nuts | 25 (buy 28) | all of the above |
| SS M5 **large washers (DIN 9021, OD 15 mm)**, one type everywhere | ~44 (buy 50) | under every head and nut. Under the panel lip they replace the penny washers: OD 15 covers the 10 mm slot, a plain M5 washer (OD 10) falls in |
| U-bolts, M8, **inside width 31 to 32 mm** (pipe OD 30.7), **inside height 55 mm or more** (straight leg 40 mm or more past the pipe centre line), thread 20 mm or more, SS or galvanised | 4 | 2 for the head plate, 2 for the box plate. The owner wrote "3.2" width: read as 32 mm, confirm. A 1 in (34 mm) U-bolt is 3 mm loose: it still clamps but needs more thread |
| Pipe end cap for a 30.7 mm OD pipe | 1 | check against the real pipe |
| PG9 glands | 4 + 1 | PDF lists 1 |
| Pipe end cap, UV cable ties, anti-seize, neutral-cure silicone | | silicone only for gland threads |
| HSS drills 5.5 / 8.5 mm only, countersink, files, hacksaw, phone angle app | | |

## Build order
1. Measure the pipe OD and the U-bolt leg spacing; confirm the slot access with one bolt.
2. Cut and drill everything; deburr. Mark every part so the holes are not mixed up.
3. Bolt cross bars to the panel slots (M5 large washers under the lip), then the spine to the
   cross bars. Check the junction box clears the spine.
4. Fit ears to the plate. Pin the spine to ear 1 (P), the strut to the spine (S) and to
   ear 2 (Q).
5. Lay the plate against a pipe and check the panel reads **35 degrees +/-2** with a phone
   on the glass. If it is off by more, file one strut hole into a short slot.
6. Fit VEML shelf (drill its box holes from the real box), box plate, enclosures, cables.
7. Bench-test power, then install. Mark a line across each U-bolt and the pipe with a paint
   pen to spot slipping. Tighten the U-bolts firmly: they also resist twisting.

3D view of this design: [diagrams/mount-3d.html](diagrams/mount-3d.html) (open in a normal
browser with internet). Click a part for its size and holes; "Spread parts" shows how it
goes together.

## Open
- Pipe outer diameter: 30.7 mm from the circumference vs 2 cm quoted. Measure with
  calipers or a drill gauge before ordering U-bolts. If the OD were really 20 mm the
  U-bolts would be M6 with about 21 mm inside width, legs 28 apart, and the plate could
  narrow to ~50 mm.
- Nut clearance at the two spine joints: the nut or bolt head on the panel side of a cross
  bar has only the gap to the back sheet (unknown, a few mm). If under ~6 mm, use
  countersunk M5 screws there.
- Ear spacing on both boxes; slot access check.
- Junction-box height on the real panel.
- The 3D and layout drawings still use an assumed 397 x 280 mm panel and the old box bar
  (63 x 5 x 400), shelf (40 x 40 x 3 x 120), 6.5 mm pin holes and 300 x 350 label size: update to
  353 x 303 x 20, 5.5 mm pin holes and the sizes above. `mount-3d.html` and `mount-3d-phone.html` are hand-written, so edit them
  directly; `design_data.py` is for the generated drawings.
- Panel: row spacing along the 353 mm length, lip or side wall (slot width is now 6 mm, known).
- Main box: 90 mm hole spacing against ears "at the two ends" of a 240 mm box does not look
  like the same thing: confirm on the real box. VEML box height.
- Pole base strength (concrete collar) is a separate recommendation in design.md. Rough
  estimate, not a calculation to rely on: wind on the panel at ~120 km/h is about 10 kgf,
  acting about 0.2 m from the clamps.
