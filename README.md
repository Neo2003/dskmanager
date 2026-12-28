# ManageDsk Qt (Linux port, C++ / Qt6)

Free reimplementation of **ManageDsk v0.20** (Amstrad CPC DSK file manager)
in C++17 / Qt6 for Linux, faithful to the interface and features shown in the screenshots.

## Features

- French interface (FR / EN / ES) close to the original:
  - Catalog table: File name, User, Read-only, Hidden, Type, Size
  - Header « DSK file content (KB used/free: x/y) »
  - Add / Export / Rename / Delete file(s)
  - Import: Force BINARY / Force ASCII / User choice
  - Export: With header / Without header
  - View sectors, View Directory, View file
  - Create DSK, Read DSK, Save DSK, Save as
  - Allow more than 42 tracks, Use two windows
  - Automatic cleaning of AMSDOS headers
- Standard and EXTENDED DSK, single/double sided, up to 80 tracks (16-bit blocks).
- Drag & drop a `.dsk` file onto the window to open it; in two-panel mode, the DSK is loaded into the panel where it is dropped.
- "Use two windows" mode (like the original): the window widens and
  displays two DSK panels side by side, with `Copy =>`, `Copy <=`,
  `Swap` and `Compare`.
- **View file**:
  - Hexadecimal mode
  - Listing mode (full Locomotive BASIC decoder: tokens 0x80–0xFE,
    functions 0xFF, variables, numbers, hex strings, CPC floats, REM, etc.)
  - Z80 disassembly mode (full instruction set, CB/ED/DD/FD prefixes, IX/IY)
  - Dams mode (READ / WRITE / CALL / END annotation)
  - Video memory mode faithful to the original: 640×400 rendering, modes 0/1/2,
    flat screen, number of columns (1–128) and lines (1–200),
    offset, PNG save
  - Colour picker (16 clickable pens) on a single page:
    - left: the **27 CPC colours** (exact ASIC RGB table measured by PicoGX,
      https://neo2003.github.io/PicoGX/ColorTable.html, with BASIC number, INKR,
      canonical hex and ASIC RGB)
    - right: **12-bit CPC Plus 3D picker** (HSV quantised to 4 bits/channel):
      2D area X = clarity (left light → right vivid), Y = darkness (top light
      → bottom black); vertical slider on the right = hue (real rainbow track);
      each axis is independent and dragging continues outside the control
      (Y clamped, X ignored on the hue slider); all 4096 combinations are
      reachable; compact vertical, resizable layout:
      adaptive CPC squares 0–26 (FlowLayout + size computed to fit in
      width/height), centred square Plus picker with text fields just
      below it, preview stretched across the full width
    - below: 0-15 text fields for Red/Green/Blue, **RGB** field
      (3 hex digits R,G,B) and **GRB** field in CPC Plus register format `0x0GRB`
      (G bits 11-8, R bits 7-4, B bits 3-0; 4-bit component × 17)
      — sources: Arnold V Spec, Caprice32 asic.c, CPCWiki ASIC, Quasar/roudoudou
  - 80-column line skip, editable start address, "Save as"
- **File information** (double-click or right-click):
  - Name, User, Type (BASIC / protected BASIC / BINARY)
  - Read-only, Hidden
  - Start address, Length, Entry point (hex + decimal kept in sync)
  - Editing of attributes, name, user and AMSDOS header
- **View Directory**: raw entries (User, Name, Page, Size, Blocks), hexadecimal display.
- **View sectors**: sector list + hexadecimal dump.
- Compatible command-line mode:
  - `-L<dsk>` read, `-C` create, `-A<file|pattern>` add, `-S<dsk>` save
  - `-I<path>/<NAME>/<TYPE>/<LOAD>/<ENTRY>` add with AMSDOS header

## Qt Designer interface (.ui)

The complete interface is described in `.ui` files editable with Qt Designer:
- `src/mainwindow.ui` — main window (left/right panels promoted to `DskPanel`, global options)
- `src/dskpanel.ui` — DSK panel (catalog, buttons, import/export, path)
- `src/fileinfodialog.ui` — "File information"
- `src/fileviewerdialog.ui` — "View file" (hex/listing/disassembly/video tabs)
- `src/directorydialog.ui` — "View Directory"
- `src/sectordialog.ui` — "View sectors"

Open with Designer (`qt6-tools` package):
```sh
designer src/mainwindow.ui
```
The widgets are then retrieved in code via `ui->...` (CMake AUTOUIC).

## Building

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

Dependencies: `qt6-base`, `cmake`, `g++` (C++17).

## Usage

```sh
./build/managedsk [file.dsk]
```

## Tests

- Catalog, block read/write, AMSDOS headers (including non-standard ones)
- Add / export / rename / delete / save / re-read (round trip)
- BASIC decoding and Z80 disassembly verified on the Commando DSK (Elite Systems)
- Control screenshots: `/root/managedsk_qt_*.png`