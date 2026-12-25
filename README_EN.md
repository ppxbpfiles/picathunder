# PICathunder (v0.1.4)

[日本語 README](README.md)

PICathunder is a 64-bit Windows image viewer featuring the classic X68000 PIC-style lightning-chain drawing effect, borderless translucent overlay display, thumbnail gallery, comic/archive reader, photo selection (tournament comparison), basic image editing, and a keyboard-driven dual-window filer mode.

It supports WIC, statically linked `libjpeg-turbo`, and 64-bit Susie image plugins (`*.sph`).

## Requirements

- Windows 64-bit or Wine

## Features

- **Japanese / English UI**: Automatically follows the OS UI language (`Language=auto`), or can be switched manually to Japanese (`ja`) or English (`en`) in Settings (`Ctrl + ,`) or `picathunder.ini`.
- **6-Mode Tab Bar**: Fixed top-left mode switcher with shortcuts:
  - `View (Ctrl+1)`: Single-image viewer with borderless translucent backdrop (Picasa-style), filmstrip, area zoom, and EXIF/histogram overlay (`I`).
  - `Thumbs (Ctrl+2)`: Thumbnail gallery with Justified Grid / Square Tile toggle (`T`), grouping (`G`), sorting, size slider, and `-fitwin` pop-out (`Middle-click` or `Shift + Enter`).
  - `Book (Ctrl+3)`: Two-page spread (`W`), right-to-left manga order (`M`), page-turn animation (`A`), seekbar, and direct archive reading (`.zip`/`.cbz`/image `.pdf` built-in; `.rar`/`.cbr`/`.7z`/`.tar`/`.lzh` via `UnRAR64.dll` / `7z.dll`).
  - `Edit (Ctrl+4)`: Side-by-side Before/After editor with crop (`Ctrl+Y`), straighten (`Ctrl+T`), drawing tools (`Ctrl+D`), resize (`Ctrl+R`), auto-level (`Shift+U`), and batch CLI conversion.
  - `Select (Ctrl+5)`: Two-image tournament comparison (`V`) with synced zoom loupe (`Shift` / right-button hold), `Q`/`W` card lock, and one-key move to `_selected` folder (`K` / `F10`).
  - `Filer (Ctrl+6)`: Keyboard-driven filer with Detail List / Thumbnail view (`V`), Tile / Gallery layout toggle (`T`), dual-window partner copy/move (`C`/`M`/`Tab`), file operations (`D`/`K`/`R`/`L`/`A`), and incremental Migemo search (`/` or `Ctrl+F`).
- **Fit-to-Image Window (`-fitwin` / `--fitwin`)**: Opens an image-only window (no mode bar) sized to the image, auto-resizing the window when zooming in or out. Stays always-on-top by default (`FitWinTopmost=1`) without overwriting normal `picathunder.ini` window settings.
- **Caching & Decoders**: Multi-threaded RAM prefetch cache (default 192 MB) and SQLite disk thumbnail cache (`thumbcache.db`, default 256 MB). Supports ICC color management, Focus Peaking (`H`), RAW fast preview + `libraw.dll` full decode (`J`), and 64-bit Susie plugins (`*.sph`).
- **Thunder & Pseudo 4-Color Effects**: Optional X68000 PIC-style lightning render (`E` to toggle, `P` to play once, `1`–`5` for color count) and real-time 4-color tone curve (`G`).

## Main Shortcuts

| Key | Action |
|---|---|
| `Ctrl + 1`..`6` | Switch mode (View / Thumbs / Book / Edit / Select / Filer) |
| `←` / `→`, `Space` | Previous / Next image (or page) |
| `Z`, `+` / `X`, `-` | Zoom in / out (also mouse wheel) |
| `C` / `0` / Middle-click | Fit to window ⇔ 100% actual size |
| `L` / `R` | Rotate 90° CCW / CW |
| `Tab` | Toggle View ⇔ Thumbs (in Filer: switch to partner window) |
| `N` | Toggle folder tree sidebar (saved per mode) |
| `F` / `T` | Toggle borderless fullscreen ⇔ window / Cycle backdrop |
| `I` / `H` / `J` | Info & histogram / Focus peaking / RAW decode (`libraw.dll`) |
| `W` / `M` / `A` | Spread / RTL manga order / Page-turn animation |
| `V` / `F8` | Tournament Select mode / 2–4 image Multi-compare |
| `K` / `F10` | Move current image to `_selected` folder |
| `Ctrl + ,` | Open Settings dialog |
| `F1` / `?` | Show / hide keyboard shortcuts overlay |
| `Esc` / `Q` | Quit |

## Build

Cross-compile on Linux using MinGW-w64 (`x86_64-w64-mingw32-gcc`):

```sh
make deps
make all
```

Output: `build/picathunder.exe`

## License

Source code is licensed under the [MIT License](LICENSE).  
Prebuilt binaries statically link `libjpeg-turbo` and `SQLite`; see [THIRD_PARTY_LICENSES.md](THIRD_PARTY_LICENSES.md) for details.
