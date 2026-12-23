# Build drawings

Draft for assembly. The switch circuit, new pin map and box layout are **untested**.
The box size and several module sizes are assumed.

| File | What it is |
|---|---|
| `build-guide.html` | Everything on one page, with tick boxes. Start here |
| `agrinode-3d.html` | Interactive 3D view (needs internet for the 3D library) |
| `mount-3d.html` | Interactive 3D view of the DIY panel and enclosure mount (fixed 35 degrees). Hand-written, not made by `generate.py`. Needs internet for the 3D library. Design only, not built |
| `wiring.svg` | Wiring diagram |
| `pinouts.svg` | Header pins and transistor legs |
| `connections.md` | Point-to-point table |
| `layout.svg` | Main enclosure layout |
| `field.svg` | Pole and sensor elevation |

Edit `design_data.py` (parts, sizes, connections) or `3d_template.html`, then run:

```powershell
python generate.py
```

The generated files are overwritten. The schematic's routing is drawn by hand in
`generate.py`, so a changed connection must be updated there too.

**As built (18 December):** the two INA219 addresses match the drawings: solar panel
0x40, 5 V supply 0x41 (A0 bridged). The 8 December build had them the other way round.
