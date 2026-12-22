#include "img_loader.h"
#include <turbojpeg.h>
#include <wincodec.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <stdio.h>

/* -------------------------------------------------------------------------
 * Susie 00IN (*.sph) plugin discovery & loading
 * ------------------------------------------------------------------------- */

typedef int (WINAPI *SpiIsSupportedW_fn)(LPCWSTR, void *);
typedef int (WINAPI *SpiIsSupportedA_fn)(LPCSTR, void *);
typedef int (WINAPI *SpiGetPictureW_fn)(LPCWSTR, LONG_PTR, unsigned int, HLOCAL *, HLOCAL *, void *, LONG_PTR);
typedef int (WINAPI *SpiGetPictureA_fn)(LPCSTR, LONG_PTR, unsigned int, HLOCAL *, HLOCAL *, void *, LONG_PTR);
typedef int (WINAPI *SpiGetPluginInfoA_fn)(int, LPSTR, int);

typedef struct SusiePlugin {
    HMODULE             mod;
    wchar_t             name[128];
    SpiIsSupportedW_fn  is_sup_w;
    SpiIsSupportedA_fn  is_sup_a;
    SpiGetPictureW_fn   get_pic_w;
    SpiGetPictureA_fn   get_pic_a;
} SusiePlugin;

#define MAX_SUSIE_PLUGINS 64
static SusiePlugin g_plugins[MAX_SUSIE_PLUGINS];
static int g_num_plugins = 0;
static int g_plugins_loaded = 0;
static CRITICAL_SECTION g_susie_cs;
static int g_susie_cs_init = 0;

static void get_exe_dir(wchar_t *buf, DWORD cap)
{
    DWORD len = GetModuleFileNameW(NULL, buf, cap);
    if (len == 0 || len >= cap) {
        buf[0] = L'\0';
        return;
    }
    while (len > 0 && buf[len - 1] != L'\\' && buf[len - 1] != L'/')
        len--;
    buf[len] = L'\0';
}

static void scan_susie_dir(const wchar_t *dir)
{
    wchar_t pattern[MAX_PATH * 2];
    WIN32_FIND_DATAW fd;
    HANDLE hFind;

    if (!dir || !dir[0] || g_num_plugins >= MAX_SUSIE_PLUGINS)
        return;

    _snwprintf(pattern, MAX_PATH * 2 - 1, L"%ls*.sph", dir);
    pattern[MAX_PATH * 2 - 1] = L'\0';

    hFind = FindFirstFileW(pattern, &fd);
    if (hFind == INVALID_HANDLE_VALUE)
        return;

    do {
        wchar_t full[MAX_PATH * 2];
        HMODULE mod;
        SpiGetPluginInfoA_fn info_a;
        char type_buf[16] = "";
        int dup = 0, i;

        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            continue;
        if (g_num_plugins >= MAX_SUSIE_PLUGINS)
            break;

        for (i = 0; i < g_num_plugins; i++) {
            if (_wcsicmp(g_plugins[i].name, fd.cFileName) == 0) {
                dup = 1;
                break;
            }
        }
        if (dup)
            continue;

        _snwprintf(full, MAX_PATH * 2 - 1, L"%ls%ls", dir, fd.cFileName);
        full[MAX_PATH * 2 - 1] = L'\0';

        mod = LoadLibraryExW(full, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
        if (!mod)
            mod = LoadLibraryW(full);
        if (!mod)
            continue;

        info_a = (SpiGetPluginInfoA_fn)GetProcAddress(mod, "GetPluginInfo");
        if (!info_a || info_a(0, type_buf, sizeof(type_buf)) < 4 ||
            strncmp(type_buf, "00IN", 4) != 0) {
            FreeLibrary(mod);
            continue;
        }

        {
            SusiePlugin *p = &g_plugins[g_num_plugins];
            memset(p, 0, sizeof(*p));
            p->mod = mod;
            wcsncpy(p->name, fd.cFileName, 127);
            p->is_sup_w  = (SpiIsSupportedW_fn)GetProcAddress(mod, "IsSupportedW");
            p->is_sup_a  = (SpiIsSupportedA_fn)GetProcAddress(mod, "IsSupported");
            p->get_pic_w = (SpiGetPictureW_fn)GetProcAddress(mod, "GetPictureW");
            p->get_pic_a = (SpiGetPictureA_fn)GetProcAddress(mod, "GetPicture");
            if ((p->is_sup_w && p->get_pic_w) || (p->is_sup_a && p->get_pic_a)) {
                g_num_plugins++;
            } else {
                FreeLibrary(mod);
            }
        }
    } while (FindNextFileW(hFind, &fd));

    FindClose(hFind);
}

static void ensure_susie_plugins(void)
{
    wchar_t dir[MAX_PATH * 2];
    wchar_t sub[MAX_PATH * 2];

    if (g_plugins_loaded)
        return;
    g_plugins_loaded = 1;

    get_exe_dir(dir, MAX_PATH * 2);
    if (!dir[0])
        return;

    /* Search exe dir, exe_dir\spi\, exe_dir\plugins\, and parent dir */
    scan_susie_dir(dir);
    _snwprintf(sub, MAX_PATH * 2 - 1, L"%lsspi\\", dir);
    sub[MAX_PATH * 2 - 1] = L'\0';
    scan_susie_dir(sub);
    _snwprintf(sub, MAX_PATH * 2 - 1, L"%lsplugins\\", dir);
    sub[MAX_PATH * 2 - 1] = L'\0';
    scan_susie_dir(sub);
    _snwprintf(sub, MAX_PATH * 2 - 1, L"%ls..\\", dir);
    sub[MAX_PATH * 2 - 1] = L'\0';
    scan_susie_dir(sub);
}

void img_loader_init(void)
{
    if (!g_susie_cs_init) {
        InitializeCriticalSection(&g_susie_cs);
        g_susie_cs_init = 1;
    }
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
}

void img_loader_shutdown(void)
{
    int i;
    if (g_susie_cs_init)
        EnterCriticalSection(&g_susie_cs);
    for (i = 0; i < g_num_plugins; i++) {
        if (g_plugins[i].mod)
            FreeLibrary(g_plugins[i].mod);
    }
    g_num_plugins = 0;
    g_plugins_loaded = 0;
    if (g_susie_cs_init) {
        LeaveCriticalSection(&g_susie_cs);
        DeleteCriticalSection(&g_susie_cs);
        g_susie_cs_init = 0;
    }
    CoUninitialize();
}

void img_loader_free(LoadedImage *img)
{
    if (!img) return;
    free(img->bgr);
    memset(img, 0, sizeof(*img));
}

/* -------------------------------------------------------------------------
 * Bilinear resize helper (top-down BGR24)
 * ------------------------------------------------------------------------- */

static int resize_bgr24(LoadedImage *img, int max_dim)
{
    int sw = img->w, sh = img->h;
    int dw, dh, dstride;
    uint8_t *dst;
    int y, x;

    if (max_dim <= 0 || (sw <= max_dim && sh <= max_dim))
        return 1;

    if (sw >= sh) {
        dw = max_dim;
        dh = (int)((double)sh * (double)max_dim / (double)sw + 0.5);
    } else {
        dh = max_dim;
        dw = (int)((double)sw * (double)max_dim / (double)sh + 0.5);
    }
    if (dw < 1) dw = 1;
    if (dh < 1) dh = 1;

    dstride = (dw * 3 + 3) & ~3;
    dst = (uint8_t *)malloc((size_t)dstride * (size_t)dh);
    if (!dst)
        return 0;

    for (y = 0; y < dh; y++) {
        double fy = ((double)y + 0.5) * (double)sh / (double)dh - 0.5;
        int y0 = (int)fy;
        int y1 = y0 + 1;
        double wy;
        const uint8_t *r0, *r1;
        uint8_t *drow = dst + (size_t)y * (size_t)dstride;

        if (y0 < 0) { y0 = 0; fy = 0.0; }
        if (y1 >= sh) y1 = sh - 1;
        wy = fy - (double)y0;
        if (wy < 0.0) wy = 0.0;
        if (wy > 1.0) wy = 1.0;

        r0 = img->bgr + (size_t)y0 * (size_t)img->stride;
        r1 = img->bgr + (size_t)y1 * (size_t)img->stride;

        for (x = 0; x < dw; x++) {
            double fx = ((double)x + 0.5) * (double)sw / (double)dw - 0.5;
            int x0 = (int)fx;
            int x1 = x0 + 1;
            double wx;
            int c;
            if (x0 < 0) { x0 = 0; fx = 0.0; }
            if (x1 >= sw) x1 = sw - 1;
            wx = fx - (double)x0;
            if (wx < 0.0) wx = 0.0;
            if (wx > 1.0) wx = 1.0;

            for (c = 0; c < 3; c++) {
                double v00 = r0[x0 * 3 + c];
                double v10 = r0[x1 * 3 + c];
                double v01 = r1[x0 * 3 + c];
                double v11 = r1[x1 * 3 + c];
                double v0 = v00 + (v10 - v00) * wx;
                double v1 = v01 + (v11 - v01) * wx;
                int v = (int)(v0 + (v1 - v0) * wy + 0.5);
                if (v < 0) v = 0;
                if (v > 255) v = 255;
                drow[x * 3 + c] = (uint8_t)v;
            }
        }
        if (dw * 3 < dstride)
            memset(drow + dw * 3, 0, (size_t)(dstride - dw * 3));
    }

    free(img->bgr);
    img->bgr = dst;
    img->w = dw;
    img->h = dh;
    img->stride = dstride;
    return 1;
}

/* -------------------------------------------------------------------------
 * WIC loader (JPEG / PNG / BMP / GIF / TIFF / ICO / etc.)
 * ------------------------------------------------------------------------- */

static int load_via_wic(const wchar_t *path, int max_dim, LoadedImage *out)
{
    IWICImagingFactory *factory = NULL;
    IWICBitmapDecoder *decoder = NULL;
    IWICBitmapFrameDecode *frame = NULL;
    IWICFormatConverter *conv = NULL;
    IWICBitmapScaler *scaler = NULL;
    IWICBitmapSource *src = NULL;
    UINT w = 0, h = 0, tw = 0, th = 0;
    int stride;
    uint8_t *bgra = NULL;
    uint8_t *bgr = NULL;
    HRESULT hr;
    int ok = 0;

    hr = CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER,
                          &IID_IWICImagingFactory, (void **)&factory);
    if (FAILED(hr) || !factory)
        return 0;

    hr = factory->lpVtbl->CreateDecoderFromFilename(
        factory, path, NULL, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &decoder);
    if (FAILED(hr) || !decoder)
        goto done;

    hr = decoder->lpVtbl->GetFrame(decoder, 0, &frame);
    if (FAILED(hr) || !frame)
        goto done;

    hr = frame->lpVtbl->GetSize(frame, &w, &h);
    if (FAILED(hr) || w == 0 || h == 0 || w > 16384 || h > 16384)
        goto done;

    tw = w;
    th = h;
    if (max_dim > 0 && ((int)w > max_dim || (int)h > max_dim)) {
        if (w >= h) {
            tw = (UINT)max_dim;
            th = (UINT)((double)h * (double)max_dim / (double)w + 0.5);
        } else {
            th = (UINT)max_dim;
            tw = (UINT)((double)w * (double)max_dim / (double)h + 0.5);
        }
        if (tw < 1) tw = 1;
        if (th < 1) th = 1;
    }

    src = (IWICBitmapSource *)frame;
    if (tw != w || th != h) {
        hr = factory->lpVtbl->CreateBitmapScaler(factory, &scaler);
        if (SUCCEEDED(hr) && scaler) {
            hr = scaler->lpVtbl->Initialize(scaler, src, tw, th, WICBitmapInterpolationModeFant);
            if (SUCCEEDED(hr)) {
                src = (IWICBitmapSource *)scaler;
                w = tw;
                h = th;
            }
        }
    }

    hr = factory->lpVtbl->CreateFormatConverter(factory, &conv);
    if (FAILED(hr) || !conv)
        goto done;

    hr = conv->lpVtbl->Initialize(
        conv, src, &GUID_WICPixelFormat32bppBGRA,
        WICBitmapDitherTypeNone, NULL, 0.0, WICBitmapPaletteTypeCustom);
    if (FAILED(hr))
        goto done;

    bgra = (uint8_t *)malloc((size_t)w * (size_t)h * 4u);
    stride = ((int)w * 3 + 3) & ~3;
    bgr = (uint8_t *)malloc((size_t)stride * (size_t)h);
    if (!bgra || !bgr)
        goto done;

    hr = conv->lpVtbl->CopyPixels(conv, NULL, w * 4u, w * h * 4u, bgra);
    if (FAILED(hr))
        goto done;

    /* Composite BGRA over dark background (X68000 black) into BGR24 */
    {
        UINT y, x;
        for (y = 0; y < h; y++) {
            const uint8_t *srow = bgra + (size_t)y * (size_t)w * 4u;
            uint8_t *drow = bgr + (size_t)y * (size_t)stride;
            for (x = 0; x < w; x++) {
                uint32_t b = srow[x * 4 + 0];
                uint32_t g = srow[x * 4 + 1];
                uint32_t r = srow[x * 4 + 2];
                uint32_t a = srow[x * 4 + 3];
                drow[x * 3 + 0] = (uint8_t)((b * a + 127u) / 255u);
                drow[x * 3 + 1] = (uint8_t)((g * a + 127u) / 255u);
                drow[x * 3 + 2] = (uint8_t)((r * a + 127u) / 255u);
            }
            if ((int)(w * 3) < stride)
                memset(drow + w * 3, 0, (size_t)(stride - (int)(w * 3)));
        }
    }

    out->w = (int)w;
    out->h = (int)h;
    out->stride = stride;
    out->bgr = bgr;
    wcsncpy(out->source_info, L"WIC", 127);
    bgr = NULL;
    ok = 1;

done:
    free(bgra);
    free(bgr);
    if (conv) conv->lpVtbl->Release(conv);
    if (scaler) scaler->lpVtbl->Release(scaler);
    if (frame) frame->lpVtbl->Release(frame);
    if (decoder) decoder->lpVtbl->Release(decoder);
    if (factory) factory->lpVtbl->Release(factory);
    return ok;
}

/* -------------------------------------------------------------------------
 * Convert Susie DIB (HLOCAL hbi + hbm) to top-down BGR24
 * ------------------------------------------------------------------------- */

static int dib_to_loaded_image(HLOCAL hbi, HLOCAL hbm, int max_dim, const wchar_t *plugin_name, LoadedImage *out)
{
    const BITMAPINFO *bmi = (const BITMAPINFO *)LocalLock(hbi);
    const uint8_t *bits = (const uint8_t *)LocalLock(hbm);
    int ok = 0;

    if (bmi && bits) {
        int w = bmi->bmiHeader.biWidth;
        int h = bmi->bmiHeader.biHeight;
        int top_down = 0;
        if (h < 0) {
            h = -h;
            top_down = 1;
        }
        if (w > 0 && h > 0 && w <= 16384 && h <= 16384) {
            int stride = (w * 3 + 3) & ~3;
            uint8_t *bgr = (uint8_t *)malloc((size_t)stride * (size_t)h);
            if (bgr) {
                HDC hdc = CreateCompatibleDC(NULL);
                BITMAPINFO dst_bi;
                void *dib_bits = NULL;
                HBITMAP hbmp;

                memset(&dst_bi, 0, sizeof(dst_bi));
                dst_bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
                dst_bi.bmiHeader.biWidth = w;
                dst_bi.bmiHeader.biHeight = -h; /* top-down */
                dst_bi.bmiHeader.biPlanes = 1;
                dst_bi.bmiHeader.biBitCount = 24;
                dst_bi.bmiHeader.biCompression = BI_RGB;

                hbmp = CreateDIBSection(hdc, &dst_bi, DIB_RGB_COLORS, &dib_bits, NULL, 0);
                if (hbmp && dib_bits) {
                    HGDIOBJ old = SelectObject(hdc, hbmp);
                    SetDIBitsToDevice(
                        hdc, 0, 0, (DWORD)w, (DWORD)h,
                        0, 0, 0, (UINT)h,
                        bits, bmi, DIB_RGB_COLORS);
                    memcpy(bgr, dib_bits, (size_t)stride * (size_t)h);
                    SelectObject(hdc, old);
                    DeleteObject(hbmp);

                    out->w = w;
                    out->h = h;
                    out->stride = stride;
                    out->bgr = bgr;
                    wcsncpy(out->source_info, plugin_name ? plugin_name : L"Susie", 127);
                    bgr = NULL;
                    ok = 1;
                    (void)top_down;
                }
                if (hdc) DeleteDC(hdc);
                free(bgr);
            }
        }
    }

    if (bmi) LocalUnlock(hbi);
    if (bits) LocalUnlock(hbm);

    if (ok && max_dim > 0)
        resize_bgr24(out, max_dim);
    return ok;
}

static int load_via_susie(const wchar_t *path, int max_dim, LoadedImage *out)
{
    uint8_t hdr[2048];
    DWORD got = 0;
    HANDLE hf;
    int i;
    char ansi_path[MAX_PATH * 2];

    if (g_susie_cs_init)
        EnterCriticalSection(&g_susie_cs);
    ensure_susie_plugins();
    if (g_num_plugins == 0) {
        if (g_susie_cs_init)
            LeaveCriticalSection(&g_susie_cs);
        return 0;
    }

    memset(hdr, 0, sizeof(hdr));
    hf = CreateFileW(path, GENERIC_READ,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hf == INVALID_HANDLE_VALUE) {
        if (g_susie_cs_init)
            LeaveCriticalSection(&g_susie_cs);
        return 0;
    }
    ReadFile(hf, hdr, sizeof(hdr), &got, NULL);
    CloseHandle(hf);
    if (got == 0) {
        if (g_susie_cs_init)
            LeaveCriticalSection(&g_susie_cs);
        return 0;
    }

    WideCharToMultiByte(CP_ACP, 0, path, -1, ansi_path, sizeof(ansi_path), NULL, NULL);

    for (i = 0; i < g_num_plugins; i++) {
        SusiePlugin *p = &g_plugins[i];
        HLOCAL hbi = NULL, hbm = NULL;
        int ret = -1;

        if (p->is_sup_w && p->get_pic_w) {
            if (!p->is_sup_w(path, hdr))
                continue;
            ret = p->get_pic_w(path, 0, 0, &hbi, &hbm, NULL, 0);
        } else if (p->is_sup_a && p->get_pic_a) {
            if (!p->is_sup_a(ansi_path, hdr))
                continue;
            ret = p->get_pic_a(ansi_path, 0, 0, &hbi, &hbm, NULL, 0);
        }

        if (ret == 0 && hbi && hbm) {
            int ok = dib_to_loaded_image(hbi, hbm, max_dim, p->name, out);
            LocalFree(hbi);
            LocalFree(hbm);
            if (ok) {
                if (g_susie_cs_init)
                    LeaveCriticalSection(&g_susie_cs);
                return 1;
            }
        } else {
            if (hbi) LocalFree(hbi);
            if (hbm) LocalFree(hbm);
        }
    }

    if (g_susie_cs_init)
        LeaveCriticalSection(&g_susie_cs);
    return 0;
}

/* -------------------------------------------------------------------------
 * libjpeg-turbo direct JPEG decoder (fast DCT scaling, bypasses WIC)
 * ------------------------------------------------------------------------- */

static int load_via_libjpeg_turbo(const wchar_t *path, int max_dim, LoadedImage *out)
{
    HANDLE hf;
    LARGE_INTEGER fsize;
    uint8_t *file_buf = NULL;
    DWORD got = 0;
    tjhandle tj = NULL;
    int w = 0, h = 0, subsamp = 0, cs = 0;
    int tw, th, stride;
    uint8_t *bgr = NULL;
    int ok = 0;

    hf = CreateFileW(path, GENERIC_READ,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hf == INVALID_HANDLE_VALUE)
        return 0;

    if (!GetFileSizeEx(hf, &fsize) || fsize.QuadPart < 4 ||
        fsize.QuadPart > 64LL * 1024LL * 1024LL) {
        CloseHandle(hf);
        return 0;
    }

    /* Quick magic check (SOI = FF D8 FF) before allocating full buffer */
    {
        uint8_t sig[3];
        if (!ReadFile(hf, sig, 3, &got, NULL) || got < 3 ||
            sig[0] != 0xFF || sig[1] != 0xD8 || sig[2] != 0xFF) {
            CloseHandle(hf);
            return 0;
        }
    }

    file_buf = (uint8_t *)malloc((size_t)fsize.QuadPart);
    if (!file_buf) {
        CloseHandle(hf);
        return 0;
    }
    file_buf[0] = 0xFF;
    file_buf[1] = 0xD8;
    file_buf[2] = 0xFF;
    {
        size_t total = 3;
        size_t target = (size_t)fsize.QuadPart;
        while (total < target) {
            DWORD chunk = (target - total > 0x1000000u) ? 0x1000000u : (DWORD)(target - total);
            if (!ReadFile(hf, file_buf + total, chunk, &got, NULL) || got == 0)
                break;
            total += got;
        }
        CloseHandle(hf);
        if (total < target) {
            free(file_buf);
            return 0;
        }
    }

    tj = tjInitDecompress();
    if (!tj) {
        free(file_buf);
        return 0;
    }

    if (tjDecompressHeader3(tj, file_buf, (unsigned long)fsize.QuadPart, &w, &h, &subsamp, &cs) != 0 ||
        w <= 0 || h <= 0 || w > 16384 || h > 16384) {
        goto done;
    }

    /* Pick smallest DCT scaling factor >= max_dim so we decode fast and stay sharp */
    tw = w;
    th = h;
    if (max_dim > 0 && (w > max_dim || h > max_dim)) {
        int nfactors = 0;
        tjscalingfactor *factors = tjGetScalingFactors(&nfactors);
        if (factors && nfactors > 0) {
            int i;
            int best_w = w, best_h = h;
            for (i = 0; i < nfactors; i++) {
                int sw = TJSCALED(w, factors[i]);
                int sh = TJSCALED(h, factors[i]);
                if ((sw >= max_dim || sh >= max_dim) && sw < best_w) {
                    best_w = sw;
                    best_h = sh;
                }
            }
            tw = best_w;
            th = best_h;
        }
    }

    stride = (tw * 3 + 3) & ~3;
    bgr = (uint8_t *)malloc((size_t)stride * (size_t)th);
    if (!bgr)
        goto done;

    if (tjDecompress2(tj, file_buf, (unsigned long)fsize.QuadPart,
                      bgr, tw, stride, th, TJPF_BGR, TJFLAG_FASTDCT) != 0) {
        goto done;
    }

    out->w = tw;
    out->h = th;
    out->stride = stride;
    out->bgr = bgr;
    wcsncpy(out->source_info, L"turbojpeg", 127);
    bgr = NULL;
    ok = 1;

    if (max_dim > 0 && (out->w > max_dim || out->h > max_dim))
        resize_bgr24(out, max_dim);

done:
    free(bgr);
    if (tj) tjDestroy(tj);
    free(file_buf);
    return ok;
}

int img_loader_load(const wchar_t *path, int max_dim, LoadedImage *out)
{
    memset(out, 0, sizeof(*out));
    if (!path || !path[0])
        return 0;

    /* Fast path: libjpeg-turbo direct decode for JPEGs */
    if (load_via_libjpeg_turbo(path, max_dim, out))
        return 1;
    /* WIC for PNG / BMP / GIF / TIFF / etc. */
    if (load_via_wic(path, max_dim, out))
        return 1;
    /* Susie 00IN plugins (*.sph) */
    if (load_via_susie(path, max_dim, out))
        return 1;
    return 0;
}
