<p align="center">
  <img src="assets/logo.png" alt="PICathunder Logo" width="820">
</p>

# <img src="assets/icon.png" alt="" width="30" align="absmiddle"> PICathunder

[日本語 README](README.md)

**A lightweight, single-executable Win32 C native 6-mode image viewer for 64-bit Windows.**  
It combines **View**, **Thumbnails/Gallery**, **Book (Comic/Archive/PDF)**, **Edit**, **Tournament Photo Select**, and **Keyboard File Manager** modes into one fast binary — featuring Picasa-style translucent overlay, statically linked `libjpeg-turbo`, multi-threaded prefetch + SQLite thumbnail cache, fast RAW preview, ICC color management, 64-bit Susie plugins (`*.sph`), and external file manager sync (Paper Plane xUI, Total Commander, Directory Opus, etc.).

As a playful nod to its name, it also includes optional retro effects: the classic **X68000 Yanagisawa PIC lightning-chain drawing effect** and **Pseudo 4-Color tone curve**.

## Requirements

- Windows 64-bit or Wine (Auto Japanese / English UI via `Language=auto` / `ja` / `en`)

## Features

### 6 Integrated Modes (Top Bar / `Ctrl + 1`..`6`)

1. **View Mode (`Ctrl + 1`)**: Picasa-style borderless translucent overlay (`T` cycles Translucent / Capture Dim / Checkerboard Blue & Pink / Opaque; `F` toggles windowed mode), Fit-to-Image window (`-fitwin`), short-edge fit (`Shift` hold), repeatable box zoom up to 3200%, filmstrip, info & RGB histogram (`I`), slideshow (`F6`), folder auto-watch, and 2–4 image Multi-Compare (`F8`).
2. **Thumbnails / Gallery Mode (`Ctrl + 2` / `Tab`)**: Aspect-preserving Justified Grid ⇔ Square Tiles (`T`), sorting, grouping (`G`: None / Month / Day / Year / Folder), persistent thumbnail size (`Ctrl + Wheel` / `+` / `-` / slider), header group selection, and 64-bit dHash Similar Image Search.
3. **Book / Archive Reader (`Ctrl + 3`)**: Two-page spread (`W`), single-page cover (`CoverSinglePage=1`), auto-spread in archives, RTL/LTR (`M`), 1-page shift (`Shift + ←/→`), page-turn FX (`A`), auto margin trim, touch seekbar, and direct temp-free reading of `.zip`/`.cbz`/image-embedded `.pdf` (plus `.rar`/`.cbr`/`.7z`/`.tar`/`.lzh` via optional `UnRAR64.dll` / `7z.dll`).
4. **Edit Mode (`Ctrl + 4`)**: Before/After split comparison with synced loupe, DIBAS32-style Crop (`Ctrl + Y`, 4-corner 4x loupes, aspect/center lock, pixel coords, rotated crop), Straighten (`Ctrl + T`), Draw Tools (`Ctrl + D`), Resize (`Ctrl + R`), Auto-Level (`Shift + U` / batch `Ctrl + Shift + U`), Flip, Sharpen, multi-level Undo/Redo, and Copy Image (`Ctrl + Shift + C`).
5. **Tournament Photo Select (`Ctrl + 5` / `V`)**: Side-by-side knockout or round culling (`←`/`→`, `Shift`/right-button synced loupe 50%–400%, `Q`/`W` lock, `U` undo, `K`/`F10` multi-stage pick move to `_selected` → `_selected2`...).
6. **File Manager Mode (`Ctrl + 6`)**: FD/MIEL-style keyboard file manager (`C`/`M`/`D`/`K`/`R`/`L`/`A`/`Space`, `Tab` partner window), Detail List ⇔ Linked Thumbnails (`V`), in-window HF-style destination picker, drag-and-drop to Folder Tree, and Migemo Romaji incremental filter (`/` / `Ctrl + F`).

### Performance, Formats & Integration

- **Speed & Caching**: Statically linked `libjpeg-turbo`, multi-threaded directional prefetch, configurable RAM cache (`RamCacheMB`, 32–2048 MB) and persistent SQLite thumbnail DB (`thumbcache.db`, `DiskCacheMB`, 32–4096 MB), plus optional Direct2D GPU rendering (`UseDirect2D=1`, default OFF).
- **RAW, Color Management & Touch**: Instant embedded RAW preview (`.cr2`/`.cr3`/`.nef`/`.arw`/`.raf`/`.orf`/`.rw2`/`.dng`) with `libraw.dll` full decode toggle (`J`), Windows ICM ICC color management (default ON), Focus Peaking (`H`), native animated GIF/WebP, multi-touch gestures, and Explorer-style Folder Tree (`N`).
- **3-Path Resource Loading & Susie (`*.sph`)**: Separate GUI-configurable paths for the executable folder, **Susie Folder** (`SusiePluginDir`), and **Extra Files Folder** (`ExtraFilesDir` for `7z.dll`, `UnRAR64.dll`, `libraw.dll`, `migemo.dll`/dict, `4color4.cur`, etc.), plus a GUI Susie Plugin Manager.
- **External File Manager Sync & CLI Batch**: Sync cursor on close (`OnExitCommand` / `OnExitCondition`) with **Paper Plane xUI (PPx)**, Total Commander, Directory Opus, afxw, Tablacus Explorer, XYplorer, or Explorer. Supports `@list.txt` response files, 3 external apps (`Alt + 1..3`), and headless CLI batch convert/resize (`--format` / `--resize` / `--autolevel`).

### Optional Retro & Fun Effects

- **Lightning Effect (`E` / `P`, default OFF)**: The namesake feature — quantizes the image (16/32/64 colors, 1-bit B&W, or 4-level gray) and draws it with the X68000 PIC chain algorithm before revealing full color.
- **Pseudo 4-Color Tone Curve (`G`)**: Real-time 4-color manga tinting with built-in or external `.cur` / `.amp` curve files.

## Controls

### Mouse

| Action | Behavior |
|---|---|
| Wheel on image | Zoom in / out around cursor |
| Wheel on filmstrip | Previous / Next file |
| Left-drag (fitted) | Box zoom to selected area |
| Left-drag (zoomed) | Pan image |
| Right-drag / `Shift + Left-drag` | Box zoom (repeatable while zoomed) |
| Double-click / Middle-click | Toggle Fit ⇔ 100% actual size (or Open File when empty) |
| Click background outside image | Close viewer (borderless mode) |
| Right-click (no drag) | Context menu |
| Hover bottom / top edge | Reveal filmstrip & HUD / top bar & mode bar |
| Drag & Drop | Open dropped file(s) (in File Manager: drag items onto Folder Tree to move, `Ctrl`+drop to copy) |

### Keyboard

| Key | Action |
|---|---|
| `←` / `→`, `PageUp` / `PageDown` | Fitted: Prev / Next image (reversed in RTL); Zoomed: Pan left / right |
| `↑` / `↓` | Zoomed: Pan up / down; Fitted: Thunder speed (1–5) |
| `Shift` (hold) | View / Multi-Compare: Short-edge fit (`Shift + Arrows` or mouse to pan); Select: Synced zoom loupe |
| `Shift + ←` / `→` | Shift 2-page spread by 1 page |
| `Ctrl + 1`..`6` | Switch mode (`1`: View / `2`: Thumbnails / `3`: Book / `4`: Edit / `5`: Select / `6`: File Manager) |
| `Tab` | Toggle View ⇔ Thumbnails (in File Manager: switch to partner window; in Select: Knockout ⇔ Round) |
| `N` | Toggle Explorer-style folder tree sidebar (remembered per mode) |
| `F` | Toggle Borderless Fullscreen ⇔ Normal Window |
| `T` | Cycle backdrop (Translucent → Capture → Opaque) (in Gallery / File Manager thumbs: Tile ⇔ Grid) |
| `Z` / `+`, `X` / `-` | Zoom in / Zoom out |
| `C` / `0` | Fit to window ⇔ 100% actual size |
| `L` (`[`/`,`), `R` (`]`/`.`) | Rotate 90° CCW / CW |
| `Home` / `End` | First / Last file |
| `S` / `D` / `U` | Cycle sort / Toggle descending / Toggle subfolders |
| `W` / `M` / `A` | 2-page spread / Right-to-left / Page-turn animation |
| `I` / `B` / `G` / `H` / `J` | Info & histogram / Filmstrip / 4-Color curve / Focus peaking / RAW decode (`libraw.dll`) |
| `E` / `P`, `1`..`5` | Thunder always ON / Play once, Thunder color count |
| `F1` / `?` | Show / hide keyboard shortcuts overlay |
| `F6` | Start / stop slideshow |
| `F8` | Toggle 2–4 image Multi-Compare (`2`/`3`/`4` count, `Q`/`W`/`E`/`R` lock) |
| `Insert` / `Shift + B` | Toggle current/selected images in Image Basket (`Insert`), toggle Basket tray (`Shift + B`), open/save/load list files (`--list <file>`, `--gallery`) |
| `V` | Start / exit Tournament Select mode (`Q`/`W` lock card) |
| `K` / `F10` | Move current image to pick folder (`_selected`; `Shift + K` moves all survivors in Select) |
| `Ctrl + T` / `Ctrl + Y` / `Ctrl + D` / `Ctrl + R` | Straighten / Crop / Draw tools / Resize |
| `Shift + U` / `Ctrl + Z` / `Ctrl + S` / `Ctrl + Shift + C` | Auto-Level / Undo / Save As / Copy image to clipboard |
| `Ctrl + C` / `Ctrl + E` / `Alt + 1`..`3` | Copy path / Reveal in Explorer / Send to external app |
| `Space` / `BackSpace` | Next / Previous file (`Shift + BackSpace` exits archive to parent folder) |
| `Ctrl + ←` / `→` | Previous / Next archive in the same folder |
| `O` / `Ctrl + ,` / `Esc` (`Q`) | Open file / Settings / Quit |

## Configuration (`picathunder.ini`)

Settings are saved automatically to `picathunder.ini` in the same folder as `picathunder.exe`.

| Key | Default | Description |
|---|---:|---|
| `Language` | `auto` | UI language (`auto`: follow OS, `ja`: Japanese, `en`: English) |
| `SortMode` | `0` | Normal folder/thumbnail sort (`0`: Name, `1`: Date, `2`: Size, `3`: Random) |
| `SortDesc` | `0` | Normal folder/thumbnail order (`0`: Asc, `1`: Desc) |
| `ArchiveSortMode` | `0` | Archive internal page sort (`0`: Name, `1`: Date, `2`: Size, `3`: Random) |
| `ArchiveSortDesc` | `0` | Archive internal page order (`0`: Asc, `1`: Desc) |
| `ThunderEffect` | `0` | `0`: Instant display, `1`: Thunder effect enabled |
| `ThunderColors` | `32` | Thunder quantization colors (`2` / `4` / `16` / `32` / `64`) |
| `ThunderSpeed` | `3` | Thunder speed (`1`–`5`) |
| `BackdropMode` | `2` | `4`: Checkerboard (Pink), `3`: Checkerboard (Blue), `2`: Translucent (Picasa), `1`: Capture dim, `0`: Opaque black (`--opaque`) |
| `BackdropAlpha` | `192` | Translucent backdrop opacity (`26`–`245`, default `192` ≈ 75%) |
| `WindowedMode` | `0` | `0`: Borderless fullscreen, `1`: Normal window |
| `FitWindowToImage` | `0` | `1`: Fit window size to image (`-fitwin` / `--fitwin`) |
| `StartMonitor` | `0` | Launch monitor (`0`: monitor with cursor, `-1`: primary, `1..N`: fixed monitor number). Can be overridden per launch with `--monitor <N\|cursor\|primary>`. Press `Shift+M` (or right-click menu) to move to the next monitor while running |
| `FitWinTopmost` | `1` | `1`: Keep `-fitwin` window always-on-top, `0`: Normal |
| `Filmstrip` | `1` | `1`: Show filmstrip, `0`: Hide |
| `FilmstripSize` | `0` | Filmstrip thumbnail size (`0`: Small 42px, `1`: Medium 64px, `2`: Large 96px) |
| `SeekbarInView` | `0` | `1`: Show page seekbar in View mode too, `0`: Book/Archive only |
| `ModeBarAlways` | `0` | `1`: Always show mode bar in View/Book modes, `0`: Top-edge hover |
| `TopBarAlways` | `0` | `1`: Always show top filename bar, `0`: Top-edge hover |
| `TreeVisibleModes` | `0,0,0,0,0,1` | Remembered folder tree visibility per mode (default File Manager only) |
| `HudPinned` | `0` | `1`: Pin seekbar & bottom HUD, `0`: Auto-hide |
| `InfoOverlay` | `0` | `1`: Show info & histogram overlay, `0`: Hide |
| `Pseudo4Color` | `0` | `1`: Pseudo 4-color tone curve enabled, `0`: Off |
| `SpreadMode` | `0` | `1`: 2-page spread, `0`: Single page |
| `AutoSpreadArchive` | `0` | `1`: Auto-enable 2-page spread when opening archives, `0`: Manual |
| `CoverSinglePage` | `1` | `1`: Show page 1 (cover) solo in spread mode, `0`: Spread from page 1 |
| `AutoTrimMargins` | `0` | `1`: Non-destructive display-only white margin trimming (`Shift+W` or context menu) |
| `MangaRTL` | `1` | `1`: Right-to-left (Japanese manga), `0`: Left-to-right |
| `PageFlipEffect` | `1` | `1`: Page-turn animation enabled, `0`: Off |
| `PageFlipSpreadOnly` | `1` | `1`: Animate page-turn in spread mode only, `0`: Also in single page |
| `PageFlipDurationMs` | `520` | Page-turn animation duration in ms (`100`–`2000`) |
| `PageFlipStyle` | `0` | Page-turn effect style (`0`: Book Flip, `1`: Crossfade, `2`: Slide, `3`: Blinds, `4`: Zoom Fade, `5`: Random) |
| `ColorManagement` | `1` | `1`: ICC color management enabled, `0`: Off |
| `UseDirect2D` | `0` | `1`: Direct2D GPU rendering (`--d2d`), `0`: GDI (default) |
| `SingleInstance` | `0` | `1`: Reuse existing window, `0`: Allow multiple instances |
| `LoupeScalePct` | `100` | Tournament Select zoom loupe scale (`50`–`400`%) |
| `DiskThumbCache` | `1` | `1`: SQLite disk thumbnail cache (`thumbcache.db`) enabled, `0`: Off |
| `RamCacheMB` | `192` | Main image RAM cache cap in MB (`32`–`2048`) |
| `DiskCacheMB` | `256` | SQLite thumbnail cache DB cap in MB (`32`–`4096`) |
| `ThumbMaxDim` | `384` | Max thumbnail dimension in pixels (`128`–`768`; clear disk cache in Settings to regenerate) |
| `WorkerThreads` | `0` | Background decode/thumbnail worker threads (`0`: auto 1–12 by CPU cores, `1`–`16`: fixed count) |
| `CurveFile` | *(empty)* | Tone curve file for Pseudo 4-Color (`G`). Supports **GIMP / GiCoCu text format (`.cur`)** and **Photoshop binary format (`.amp`, 768/1024/1280 bytes)** (configurable in Settings -> Effects; auto-detects `4color4.cur` if empty) |
| `SelectFolder` | `_selected` | Destination folder for `K` / `F10` pick move (relative or absolute) |
| `OnExitCommand` | *(empty)* | Command to execute on exit for external file manager integration. `%s` (or `%1`) is replaced with the full path of the last viewed file (or archive). Also configurable via CLI `--on-exit "<command>"` |
| `OnExitCondition` | `0` | Execution condition for `OnExitCommand` (`0`: always, `1`: only when target executable is running, `2`: only when target executable is NOT running) |
| `SusiePluginDir` | *(empty)* | Additional folder for `*.sph` Susie plugins |
| `ExtraFilesDir` | *(empty)* | Extra folder (separate from app/Susie folder) for `7z.dll`, `UnRAR64.dll`, `libraw.dll`, `migemo.dll`/dict, `4color4.cur`, etc. |
| `GalleryThumbSize` | `180` | Gallery thumbnail size in px (`40`–`360`, saved automatically) |
| `GalleryTileMode` | `0` | Gallery layout (`0`: Justified Grid, `1`: Square Tiles, saved automatically) |
| `DecoderOrder` | `0` | `0`: JPEG→WIC→Susie, `1`: WIC→Susie, `2`: Susie→JPEG→WIC, `3`: Susie→WIC, `4`: WIC only, `5`: Susie only, `6`: JPEG→Susie→WIC |
| `SusiePriority` | *(empty)* | Comma-separated prioritized Susie plugin filenames |
| `SusieExclude` | *(empty)* | Comma-separated disabled Susie plugin filenames |
| `SusieExtRules` | *(empty)* | Per-plugin extension rules (e.g. `ifwebp.sph=*.webp;*.avif`) |
| `ExternalApp1`–`3` | *(empty)* | External application executables (labels: `ExternalApp1Name`–`3`) |

### Using Alongside `ifcover.sph`

If `ifcover.sph` (for PPx) is placed in the same folder or `spi\`, PICathunder already handles ZIP / CBZ / RAR / CBR / 7z / CB7 / PDF natively. In Settings -> `Plugin Manager`:

- **If you do not need EPUB / MOBI cover previews in PICathunder**:
  - Uncheck `ifcover.sph` to disable it inside PICathunder (this does not affect `ifcover.sph` in PPx).
- **If you want EPUB / MOBI / AZW3 cover previews in PICathunder**:
  - Keep `ifcover.sph` checked, select it, and restrict its target extensions to `*.epub;*.mobi;*.azw;*.azw3` so ZIP / RAR / 7z / PDF remain handled natively by PICathunder.

### External File Manager Integration (On-Exit Command: Purpose & Examples)

When you launch a viewer from an external file manager and browse through many images, closing the viewer normally leaves the file manager's cursor back on the first image you opened.

By setting `On Exit Cmd` in Settings (`OnExitCommand` in `picathunder.ini`) or passing `--on-exit` on the command line, **PICathunder automatically executes the command on exit with `%s` (or `%1`) replaced by the full path of the last viewed file** (or the archive file itself when viewing inside an archive).

Typical uses:
- Automatically sync your external file manager's cursor to the last viewed image when closing PICathunder
- Pass the last viewed file path to a custom script or another tool on exit

CLI `--on-exit` takes priority over `OnExitCommand` in `picathunder.ini` for that session without overwriting the saved setting.

- **Paper Plane xUI (PPx)** (jump PPc cursor to the last viewed file on exit):
  - In Settings (`On Exit Cmd`) or `picathunder.ini`:
    ```ini
    OnExitCommand=ppcw.exe -r -k *jumppath "%s" -entry
    ```
  - Via command line:
    ```text
    picathunder.exe --on-exit "ppcw.exe -r -k *jumppath \"%s\" -entry" "%FCD"
    ```
- **Total Commander**:
  ```ini
  OnExitCommand=TOTALCMD64.EXE /O /S /L="%s"
  ```

### Registering in Windows "Default apps"

Click `Register as Default App` in Settings (or run `picathunder.exe --register`) to register PICathunder and its supported image extensions under `HKCU` (no administrator privileges required), making it selectable in Windows "Default apps" and "Open with". Use `Unregister` (or `--unregister`) to remove the registry entries.

## Build

Cross-compile on Linux using MinGW-w64 (`x86_64-w64-mingw32-gcc`):

```sh
make deps
make all
```

Output: `build/picathunder.exe`

## License

Source code is licensed under the [MIT License](LICENSE).

Prebuilt binaries statically link `libjpeg-turbo` and `SQLite`. See [THIRD_PARTY_LICENSES.md](THIRD_PARTY_LICENSES.md) for third-party license details.
