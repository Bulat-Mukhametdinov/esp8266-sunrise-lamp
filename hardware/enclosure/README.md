# Enclosure CAD & 3D-Printable Parts

Custom modular enclosure designed in **SolidWorks** to house the NodeMCU ESP8266, DS3231 RTC (`HW-084`), GX16 strip connector, KY-040 rotary encoder, and MAX98357A amplifier + speaker.

![3D printable enclosure parts grid](../../docs/images/enclosure_parts_grid.png)

## Printable Parts (`stl/` and `cad/`)

All 7 unique printable components are provided as ready-to-slice `.stl` meshes in [`stl/`](stl/) alongside their native SolidWorks `.SLDPRT` sources in [`cad/`](cad/).

| STL File | SolidWorks Source | Bounding Box (mm) | Material | Qty | Role |
| --- | --- | --- | --- | --- | --- |
| [`shell_bottom.stl`](stl/shell_bottom.stl) | [`shell_botom.SLDPRT`](cad/shell_botom.SLDPRT) | `38.0 × 3.0 × 65.0` | ABS | 1 | Base plate |
| [`shell_face.stl`](stl/shell_face.stl) | [`shell_face.SLDPRT`](cad/shell_face.SLDPRT) | `38.0 × 4.5 × 29.5` | ABS | 1 | Front panel |
| [`shell_side.stl`](stl/shell_side.stl) | [`shell_side.SLDPRT`](cad/shell_side.SLDPRT) | `65.0 × 3.0 × 14.5` | ABS | 2 | Left & right side walls (identical geometry) |
| [`shell_top_base.stl`](stl/shell_top_base.stl) | [`shell_top_base.SLDPRT`](cad/shell_top_base.SLDPRT) | `38.6 × 3.0 × 32.0` | ABS | 1 | Upper frame base |
| [`shell_top.stl`](stl/shell_top.stl) | [`shell_top.SLDPRT`](cad/shell_top.SLDPRT) | `38.0 × 65.0 × 12.1` | ABS | 1 | Upper housing cover |
| [`shell_adapter.stl`](stl/shell_adapter.stl) | [`shell_adapter.SLDPRT`](cad/shell_adapter.SLDPRT) | `42.0 × 13.0 × 42.0` | ABS | 1 | Top mounting adapter |
| [`shell_cap.stl`](stl/shell_cap.stl) | [`shell_cap.SLDPRT`](cad/shell_cap.SLDPRT) | `45.0 × 30.0 × 45.0` | ABS | 1 | Upper cap with cutouts for encoder / speaker |

> **Filename note:** `shell_botom.SLDPRT` keeps its original spelling inside `cad/` so local SolidWorks assembly references remain intact; the printable mesh is exported cleanly as `shell_bottom.stl`.

## Detail Views (Latest Additions)

![Adapter and cap detail renders](../../docs/images/enclosure_detail_views.png)

## Printing Notes

- **Material:** Printed in **ABS** (PETG or ASA also work; avoid PLA near warm regulators if enclosed tightly).
- **Side walls:** Print `shell_side.stl` twice (`Qty: 2`).
- **Remaining print queue (WIP):** `shell_adapter.stl` and `shell_cap.stl` are the latest parts queued for printing and test fitting.

## External Reference Models (Not Included in Git)

The full local SolidWorks assembly (`assembly.SLDASM`) references third-party off-the-shelf component models downloaded from community CAD libraries (`NodeMCU ESP8266.SLDPRT`, `DC3231.SLDASM`, `Encoder KY-040.SLDPRT`, `MAX98357A.SLDASM`, `Speaker.SLDPRT`, `GX16.SLDPRT`). They are intentionally excluded from Git to keep the repository lightweight and free of third-party binary assets.

Future improvements:
- Export neutral `.step` (`AP214`) files for non-SolidWorks CAD users (Fusion 360, FreeCAD, Onshape).
- Attach a full assembly screenshot/render and a SolidWorks Pack-and-Go archive to GitHub Releases once the final enclosure revision is assembled.
