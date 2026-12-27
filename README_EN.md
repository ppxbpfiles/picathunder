# PICathunder (v0.1.6)

[日本語 README](README.md)

PICathunder is a 64-bit Windows image viewer that recreates the classic X68000 PIC-style lightning-chain drawing effect (originally devised by Yanagisawa), combined with borderless translucent overlay display, thumbnail gallery, comic/archive reader, tournament photo culling, basic image editing, and a keyboard-driven filer mode.

It supports WIC, statically linked `libjpeg-turbo`, and 64-bit Susie image plugins (`*.sph`).

## Requirements

- Windows 64-bit or Wine

## Features

- **Japanese / English UI**: Automatically follows the OS display language (`Language=auto`), or can be manually switched to Japanese (`ja`) or English (`en`) in Settings (`Ctrl + ,`) or `picathunder.ini`.
- **Top Mode Switcher Bar**: Houses a shared `Tree(N)` button on the far left, 6 mode tabs (`View(Ctrl+1)` / `Thumbnails(Ctrl+2)` / `Book(Ctrl+3)` / `Edit(Ctrl+4)` / `Select(Ctrl+5)` / `Filer(Ctrl+6)`), and a Fullscreen ⇔ Windowed toggle button on the top right. In View and Book modes, the bar auto-hides and appears when hovering near the top edge (configurable to always-visible via `ModeBarAlways` / `TopBarAlways`). Folder tree visibility is remembered per mode (`TreeVisibleModes`, default Filer-only).
- **Filer Mode (`Ctrl + 6`)**: Keyboard-driven FD/MIEL-style filer supporting `C` (Copy), `M` (Move), `D` (Delete), `K` (New Folder), `R` (Rename), `L` (Drive), `A` (Attributes), `Space` (Mark), and `Tab` (Switch focus to partner window). Toggle between Detail List and Linked Thumbnails with `V`, and between Square Tile and Justified Gallery layout with `T`.
  - Pressing `C` or `M` opens an in-window 2–3 column HF-style destination picker (`→`/double-click to open folder, `←`/`BackSpace` for parent, `L` for drives, `K` for new folder, `Tab` for direct path entry, `Enter` to execute).
  - Dragging items from the list or thumbnails directly onto the left folder tree moves them (`Ctrl`+drop to copy).
  - Opening two Filer windows links them automatically as partner windows for copy/move and `Tab` switching.
  - Press `/` or `Ctrl + F` for incremental Romaji/Japanese Migemo filtering.
- **Fit-to-Image Window (`-fitwin` / `--fitwin`)**: Opens an image-only window (mode bar hidden) sized to fit the image, automatically resizing the window when zooming in or out. Stays always-on-top by default (`FitWinTopmost=1`, toggleable via right-click menu) without overwriting normal `picathunder.ini` window settings. From Thumbnails mode, middle-click, `Shift + Enter`, or right-click → `Open in Fit Window (-fitwin)` opens the selected image in a separate `-fitwin` window.
- **Borderless Translucent Overlay (Picasa-style)**: Dims only the fullscreen background with real-time translucency while keeping the image and UI opaque (`BackdropAlpha` adjustable). Press `T`, right-click, or open Settings to cycle `Translucent (Picasa) / Capture Dim / Checkerboard (Blue / Pink) / Opaque (Black)`. Use `--opaque` or `BackdropMode=0` to force opaque startup. Press `F` (or the top-right button) to toggle between borderless fullscreen and a normal window.
- **Explorer-style Folder Tree (`N` / `Tree(N)` button)**: Collapsible left sidebar with Quick Access (Desktop, Pictures, Documents, Downloads) and all logical drives. Hold `Shift` while hovering over folders to switch folders rapidly (`Shift + Ctrl` auto-expands subfolders). Supports auto-sync (`[◎]`), drag-resizing, wheel scrolling, and drag-and-drop from Filer mode.
- **Thumbnails / Gallery View (`Tab` / `Ctrl + 2`)**: Toggle between aspect-preserving Justified Grid and edge-to-edge Square Tiles (`T`). Includes a top sort menu, grouping (`G`: None / Month / Day / Year / Folder), thumbnail size slider (`Ctrl + Wheel` / `+` / `-`), click-header group selection, and non-blocking background progress indicator. Selected images can be sent directly to Tournament Select (`V`) or moved to the pick folder (`F10` / `K`).
- **Multi-Touch & Gesture Support**: Two-finger pinch to zoom (or resize thumbnails in Gallery), horizontal swipe / left-right 25% edge tap to turn pages (respecting RTL/LTR order), center tap to toggle HUD/seekbar, one-finger pan while zoomed, and touch scrolling in Gallery and Folder Tree.
- **Page Seekbar & Filmstrip**: Displays a touch-friendly page seekbar above the bottom HUD in archives and spread mode (optionally in View mode via `SeekbarInView=1`), with `[◀ Folder]` exit and `[Pin]` (`HudPinned=1`) buttons. In normal folders, hovering near the bottom edge reveals a full-width filmstrip centered on the current image.
- **Standalone Sorting & Subfolder Scan**: Sort by Name (natural numeric order), Date Modified, File Size, or Random (ascending/descending) without Explorer integration. Archive internal sort order is managed independently (`ArchiveSortMode` / `ArchiveSortDesc`, default Name ascending). Press `U` to toggle recursive subfolder scanning (resets to OFF on startup; excludes hidden and pick folders).
- **Performance, Caching & Optional Direct2D GPU Rendering**:
  - Multi-threaded directional prefetch (3 background workers) with up to 64 full images in RAM (`RamCacheMB`, default 192 MB, configurable 32–2048 MB).
  - Zero-stat RAM cache hits and thumbnail-first instant display with asynchronous full-resolution swap during rapid flipping.
  - Persistent SQLite thumbnail cache (`thumbcache.db`, `DiskCacheMB`, default 256 MB, configurable 32–4096 MB) with LRU pruning and size/mtime validation.
  - Statically linked `libjpeg-turbo` for fast JPEG decoding.
  - Optional Direct2D GPU renderer (`UseDirect2D=1` / `--d2d` / Settings checkbox, default OFF = GDI) via dynamic `d2d1.dll` loading for Windows hardware acceleration.
- **Susie Plugins (64-bit `00IN`) & Decoder Order**: Auto-detects `*.sph` plugins in the executable folder, `spi\`, `plugins\`, and a custom `SusiePluginDir`. Configure decoder priority (Built-in JPEG / WIC / Susie combinations) and per-plugin enable/order/extension rules via the GUI Plugin Manager in Settings.
- **Short-Edge Fit (`Shift` hold) & Area Box Zoom**: Hold `Shift` in View mode to fit the image's short edge to the screen and pan with the mouse or `Shift + Arrow` keys. Drag with the right mouse button (or left button while fitted) to zoom into any boxed area repeatedly up to 3200%.
- **Effects, Focus Peaking, RAW & Color Management**:
  - **Thunder Effect (optional, default OFF)**: Quantizes the image (16 / 32 / 64 colors / 1-bit B&W / 4-level gray) and draws it with the X68000 PIC chain algorithm before revealing full color (`E` to toggle always-on, `P` to play once).
  - **Pseudo 4-Color Tone Curve (`G`)**: Real-time 4-color manga tinting; supports external `.cur` / `.amp` curve files (`4color4.cur` or `CurveFile`).
  - **Focus Peaking (`H`)**: Highlights sharp high-contrast edges in red in both View and Select modes.
  - **RAW Fast Preview & `libraw.dll` Full Decode (`J`)**: Displays embedded preview JPEG instantly for `.cr2` / `.cr3` / `.nef` / `.arw` / `.raf` / `.orf` / `.rw2` / `.dng`, or switches to full RAW decoding when 64-bit `libraw.dll` is placed in the executable folder, `plugins\`, `spi\`, or `PATH`.
  - **ICC Color Management (default ON)**: Uses Windows ICM (`mscms.dll`) to convert embedded AdobeRGB / Display P3 profiles to the monitor profile, with sRGB→sRGB no-op skipping and a 4-slot `HTRANSFORM` cache (`FAST_TRANSLATE`) for fast flipping.
- **Image Info & RGB Histogram Overlay (`I`)**: Shows filename, index, resolution, zoom, size, mtime, decoder, cache count, JPEG EXIF (camera, date, exposure), and an RGB/luminance histogram.
- **Multi-Compare (`F8`) & Tournament Photo Culling (`V` / `Ctrl + 5`)**:
  - `F8`: Compare 2–4 photos side-by-side with per-panel `LOCK` (`Q`/`W`/`E`/`R`), synced 100% zoom (`Shift + Click` / `C`), and synced panning.
  - `V`: Two-image elimination tournament (`←`/`1` or `→`/`2` or click to keep, `Space` keep both, `↓`/`Delete` drop both, `U`/`BackSpace` undo, `Q`/`W` lock card, `Shift`/right-button hold for synced zoom loupe 50%–400%, `Tab` to switch Knockout vs Round mode, `K`/`F10` to move to `_selected`, `Shift + K` to move all survivors).
- **Slideshow (`F6`) & Folder Auto-Watch**: Timed slideshow (`SlideIntervalMs`, default 3000 ms) and automatic detection of newly added images in the current folder (tethered shooting, etc.).
- **Comic & Archive Reader (`Ctrl + 3`)**:
  - Two-page spread (`W`, landscape pages shown solo, center spine shadow), single-page cover (`CoverSinglePage=1`), auto-spread in archives (`AutoSpreadArchive=1`), RTL/LTR order (`M`), 1-page spread shift (`Shift + ←/→` or right-click menu), and page-turn animation (`A`).
  - Built-in `.zip`/`.cbz` and image-embedded `.pdf` readers without temp files. Optional 64-bit `UnRAR64.dll` adds streaming `.rar`/`.cbr`, and 64-bit `7z.dll` adds `.7z`/`.cb7`/`.tar`/`.cbt`/`.lzh`/`.lha` and non-standard `.zip` compression.
  - In-window confirmation overlay when moving to the next/previous archive (`Ctrl + ←/→` switches archives directly).
- **Quick Image Editing & Before/After Mode (`Ctrl + 4`)**:
  - Side-by-side Before/After comparison with `Shift`/right-button synced loupe, `[Save]` (`Ctrl+S`), `[Apply]` (`Enter`), and `[Discard]` (`Esc`).
  - Interactive Crop (`Ctrl + Y`) with 8 handles, 4-corner 4x loupes, aspect/center lock, pixel coordinates dialog, 1px/10px arrow nudging, and rotated cropping (`Ctrl + Drag` / `Q`/`E`/`0`).
  - Straighten (`Ctrl + T`), Drawing Tools (`Ctrl + D`: line, pen, filled rect, flood fill, text, color, width), Resize (`Ctrl + R`), Flip H/V, Auto-Level (`Shift + U`), Batch Auto-Level (`Ctrl + Shift + U` → `_autolevel`), Brightness/Contrast, Sharpen, Grayscale, Undo (`Ctrl + Z`), and Copy Image (`Ctrl + Shift + C`).
- **Similar Image Search**: Right-click → `Find Similar Images...` uses 64-bit perceptual hashing (dHash) to group duplicates and resized variants in Gallery view.
- **Response Files, External Apps & CLI Batch Processing**:
  - Supports `@list.txt`, `.txt`/`.lst`/`.m3u`/`.m3u8`/`.flist`/`.rsp` (UTF-16LE/UTF-8/Shift-JIS auto-detected), multi-file CLI arguments, and multi-file drag-and-drop.
  - Headless CLI batch convert/resize/auto-level: `picathunder.exe --format=jpg --resize=1920 --quality=90 --autolevel --outdir=_out @list.txt`.
  - Copy path (`Ctrl + C`), Reveal in Explorer (`Ctrl + E`), and launch up to 3 external apps (`Alt + 1..3`).
  - Multi-stage pick folder move (`K` / `F10`): moves to `_selected` (or `_selected2`, `_selected3`... when already inside a pick folder).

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
| Drag & Drop | Open dropped file(s) (in Filer: drag items onto Folder Tree to move, `Ctrl`+drop to copy) |

### Keyboard

| Key | Action |
|---|---|
| `←` / `→`, `PageUp` / `PageDown` | Fitted: Prev / Next image (reversed in RTL); Zoomed: Pan left / right |
| `↑` / `↓` | Zoomed: Pan up / down; Fitted: Thunder speed (1–5) |
| `Shift` (hold) | View: Short-edge fit (`Shift + Arrows` or mouse to pan); Select: Synced zoom loupe |
| `Shift + ←` / `→` | Shift 2-page spread by 1 page |
| `Ctrl + 1`..`6` | Switch mode (`1`: View / `2`: Thumbnails / `3`: Book / `4`: Edit / `5`: Select / `6`: Filer) |
| `Tab` | Toggle View ⇔ Thumbnails (in Filer: switch to partner window; in Select: Knockout ⇔ Round) |
| `N` | Toggle Explorer-style folder tree sidebar (remembered per mode) |
| `F` | Toggle Borderless Fullscreen ⇔ Normal Window |
| `T` | Cycle backdrop (Translucent → Capture → Opaque) (in Gallery/Filer thumbs: Tile ⇔ Grid) |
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
| `TreeVisibleModes` | `0,0,0,0,0,1` | Remembered folder tree visibility per mode (default Filer only) |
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
| `OnExitCommand` | *(empty)* | Command to execute on exit for filer integration. `%s` (or `%1`) is replaced with the full path of the last viewed file (or archive). Also configurable via CLI `--on-exit "<command>"` |
| `OnExitCondition` | `0` | Execution condition for `OnExitCommand` (`0`: always, `1`: only when target executable is running, `2`: only when target executable is NOT running) |
| `SusiePluginDir` | *(empty)* | Additional folder for `*.sph` Susie plugins and `7z.dll` |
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

### External Filer Integration (On-Exit Command: Purpose & Examples)

When you launch a viewer from an external filer and browse through many images, closing the viewer normally leaves the filer's cursor back on the first image you opened.

By setting `On Exit Cmd` in Settings (`OnExitCommand` in `picathunder.ini`) or passing `--on-exit` on the command line, **PICathunder automatically executes the command on exit with `%s` (or `%1`) replaced by the full path of the last viewed file** (or the archive file itself when viewing inside an archive).

Typical uses:
- Automatically sync your external filer's cursor to the last viewed image when closing PICathunder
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
