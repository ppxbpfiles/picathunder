#define COBJMACROS
#include "d2d_renderer.h"
#include <d2d1.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

typedef HRESULT (WINAPI *PFN_D2D1CreateFactory)(
    D2D1_FACTORY_TYPE factoryType,
    REFIID riid,
    CONST D2D1_FACTORY_OPTIONS *pFactoryOptions,
    void **ppIFactory);

/* IID_ID2D1Factory = {06152247-6f50-465a-9245-118bfd3b6007} */
static const GUID PIC_IID_ID2D1Factory = {
    0x06152247, 0x6f50, 0x465a, { 0x92, 0x45, 0x11, 0x8b, 0xfd, 0x3b, 0x60, 0x07 }
};

static HMODULE                g_hD2D = NULL;
static ID2D1Factory          *g_factory = NULL;
static ID2D1HwndRenderTarget *g_rt = NULL;
static HWND                   g_rt_hwnd = NULL;
static int                    g_rt_w = 0;
static int                    g_rt_h = 0;

static ID2D1Bitmap           *g_bmp = NULL;
static uint64_t               g_bmp_ver = 0;
static int                    g_bmp_w = 0;
static int                    g_bmp_h = 0;

static ID2D1Bitmap           *g_next_bmp = NULL;
static wchar_t                g_next_path[MAX_PATH * 2];
static int                    g_next_w = 0;
static int                    g_next_h = 0;

static ID2D1Bitmap           *g_bg_bmp = NULL;
static HBITMAP                g_bg_hbm = NULL;
static ID2D1BitmapBrush      *g_br_checker[2] = { NULL, NULL };

static uint8_t               *g_bgra_scratch = NULL;
static size_t                 g_bgra_cap = 0;

int d2d_renderer_init(void)
{
    PFN_D2D1CreateFactory pCreate;
    HRESULT hr;

    if (g_factory)
        return 1;

    if (!g_hD2D) {
        g_hD2D = LoadLibraryExW(L"d2d1.dll", NULL, 0x00000800u /* LOAD_LIBRARY_SEARCH_SYSTEM32 */);
        if (!g_hD2D)
            g_hD2D = LoadLibraryW(L"d2d1.dll");
        if (!g_hD2D)
            return 0;
    }

    pCreate = (PFN_D2D1CreateFactory)(void *)GetProcAddress(g_hD2D, "D2D1CreateFactory");
    if (!pCreate) {
        FreeLibrary(g_hD2D);
        g_hD2D = NULL;
        return 0;
    }

    hr = pCreate(D2D1_FACTORY_TYPE_SINGLE_THREADED, &PIC_IID_ID2D1Factory, NULL, (void **)&g_factory);
    if (FAILED(hr) || !g_factory) {
        g_factory = NULL;
        FreeLibrary(g_hD2D);
        g_hD2D = NULL;
        return 0;
    }
    return 1;
}

void d2d_renderer_invalidate_image(void)
{
    if (g_bmp) {
        ID2D1Bitmap_Release(g_bmp);
        g_bmp = NULL;
    }
    g_bmp_ver = 0;
    g_bmp_w = 0;
    g_bmp_h = 0;
}

static void release_next_bitmap(void)
{
    if (g_next_bmp) {
        ID2D1Bitmap_Release(g_next_bmp);
        g_next_bmp = NULL;
    }
    g_next_path[0] = L'\0';
    g_next_w = 0;
    g_next_h = 0;
}

void d2d_renderer_invalidate_backdrop(void)
{
    if (g_bg_bmp) {
        ID2D1Bitmap_Release(g_bg_bmp);
        g_bg_bmp = NULL;
    }
    g_bg_hbm = NULL;
}

void d2d_renderer_discard_target(void)
{
    int i;
    d2d_renderer_invalidate_image();
    release_next_bitmap();
    d2d_renderer_invalidate_backdrop();
    for (i = 0; i < 2; i++) {
        if (g_br_checker[i]) {
            ID2D1BitmapBrush_Release(g_br_checker[i]);
            g_br_checker[i] = NULL;
        }
    }
    if (g_rt) {
        ID2D1HwndRenderTarget_Release(g_rt);
        g_rt = NULL;
    }
    g_rt_hwnd = NULL;
    g_rt_w = 0;
    g_rt_h = 0;
}

void d2d_renderer_shutdown(void)
{
    d2d_renderer_discard_target();
    if (g_factory) {
        ID2D1Factory_Release(g_factory);
        g_factory = NULL;
    }
    if (g_hD2D) {
        FreeLibrary(g_hD2D);
        g_hD2D = NULL;
    }
    free(g_bgra_scratch);
    g_bgra_scratch = NULL;
    g_bgra_cap = 0;
}

static int ensure_render_target(HWND hwnd, int cw, int ch)
{
    if (!g_factory && !d2d_renderer_init())
        return 0;

    if (g_rt && g_rt_hwnd != hwnd)
        d2d_renderer_discard_target();

    if (!g_rt) {
        D2D1_RENDER_TARGET_PROPERTIES rt_props;
        D2D1_HWND_RENDER_TARGET_PROPERTIES hwnd_props;
        HRESULT hr;

        memset(&rt_props, 0, sizeof(rt_props));
        rt_props.type = D2D1_RENDER_TARGET_TYPE_DEFAULT;
        rt_props.pixelFormat.format = DXGI_FORMAT_B8G8R8A8_UNORM;
        rt_props.pixelFormat.alphaMode = D2D1_ALPHA_MODE_IGNORE;
        rt_props.dpiX = 96.0f;
        rt_props.dpiY = 96.0f;

        memset(&hwnd_props, 0, sizeof(hwnd_props));
        hwnd_props.hwnd = hwnd;
        hwnd_props.pixelSize.width = (UINT32)cw;
        hwnd_props.pixelSize.height = (UINT32)ch;
        hwnd_props.presentOptions = D2D1_PRESENT_OPTIONS_IMMEDIATELY;

        hr = ID2D1Factory_CreateHwndRenderTarget(g_factory, &rt_props, &hwnd_props, &g_rt);
        if (FAILED(hr) || !g_rt) {
            g_rt = NULL;
            return 0;
        }
        ID2D1HwndRenderTarget_SetDpi(g_rt, 96.0f, 96.0f);
        g_rt_hwnd = hwnd;
        g_rt_w = cw;
        g_rt_h = ch;
    } else if (g_rt_w != cw || g_rt_h != ch) {
        D2D1_SIZE_U sz;
        sz.width = (UINT32)cw;
        sz.height = (UINT32)ch;
        if (FAILED(ID2D1HwndRenderTarget_Resize(g_rt, &sz))) {
            d2d_renderer_discard_target();
            return 0;
        }
        g_rt_w = cw;
        g_rt_h = ch;
    }
    return 1;
}

static ID2D1Bitmap *upload_bgr24_to_gpu(const uint8_t *bgr24, int iw, int ih, int stride)
{
    size_t need_bytes;
    int y, x;
    D2D1_SIZE_U bsz;
    D2D1_BITMAP_PROPERTIES bprops;
    ID2D1Bitmap *bmp = NULL;
    HRESULT hr;

    if (!g_rt || !bgr24 || iw <= 0 || ih <= 0)
        return NULL;

    need_bytes = (size_t)iw * (size_t)ih * 4u;
    if (need_bytes == 0)
        return NULL;
    if (need_bytes > g_bgra_cap) {
        uint8_t *nb = (uint8_t *)realloc(g_bgra_scratch, need_bytes);
        if (!nb)
            return NULL;
        g_bgra_scratch = nb;
        g_bgra_cap = need_bytes;
    }

    for (y = 0; y < ih; y++) {
        const uint8_t *src = bgr24 + (size_t)y * (size_t)stride;
        uint8_t *dst = g_bgra_scratch + (size_t)y * (size_t)iw * 4u;
        for (x = 0; x < iw; x++) {
            dst[0] = src[0];
            dst[1] = src[1];
            dst[2] = src[2];
            dst[3] = 255;
            src += 3;
            dst += 4;
        }
    }

    bsz.width = (UINT32)iw;
    bsz.height = (UINT32)ih;
    memset(&bprops, 0, sizeof(bprops));
    bprops.pixelFormat.format = DXGI_FORMAT_B8G8R8A8_UNORM;
    bprops.pixelFormat.alphaMode = D2D1_ALPHA_MODE_IGNORE;
    bprops.dpiX = 96.0f;
    bprops.dpiY = 96.0f;

    hr = ID2D1HwndRenderTarget_CreateBitmap(
        g_rt, bsz, g_bgra_scratch, (UINT32)(iw * 4), &bprops, &bmp);
    if (FAILED(hr) || !bmp)
        return NULL;
    return bmp;
}

static int ensure_bitmap(const uint8_t *bgr24, int iw, int ih, int stride, uint64_t img_ver)
{
    if (g_bmp && g_bmp_ver == img_ver && g_bmp_w == iw && g_bmp_h == ih && img_ver != 0)
        return 1;

    d2d_renderer_invalidate_image();
    g_bmp = upload_bgr24_to_gpu(bgr24, iw, ih, stride);
    if (!g_bmp)
        return 0;

    g_bmp_ver = img_ver;
    g_bmp_w = iw;
    g_bmp_h = ih;
    return 1;
}

void d2d_renderer_preupload(const wchar_t *path, const uint8_t *bgr24, int iw, int ih, int stride)
{
    ID2D1Bitmap *bmp;
    if (!g_rt || !path || !path[0] || !bgr24 || iw <= 0 || ih <= 0)
        return;
    if (g_next_bmp && g_next_w == iw && g_next_h == ih && _wcsicmp(g_next_path, path) == 0)
        return;
    release_next_bitmap();
    bmp = upload_bgr24_to_gpu(bgr24, iw, ih, stride);
    if (!bmp)
        return;
    g_next_bmp = bmp;
    g_next_w = iw;
    g_next_h = ih;
    wcsncpy(g_next_path, path, MAX_PATH * 2 - 1);
    g_next_path[MAX_PATH * 2 - 1] = L'\0';
}

int d2d_renderer_promote_preuploaded(const wchar_t *path, uint64_t img_ver)
{
    if (!g_next_bmp || !path || !path[0] || img_ver == 0)
        return 0;
    if (_wcsicmp(g_next_path, path) != 0)
        return 0;
    d2d_renderer_invalidate_image();
    g_bmp = g_next_bmp;
    g_bmp_ver = img_ver;
    g_bmp_w = g_next_w;
    g_bmp_h = g_next_h;
    g_next_bmp = NULL;
    g_next_path[0] = L'\0';
    g_next_w = 0;
    g_next_h = 0;
    return 1;
}

static ID2D1BitmapBrush *ensure_checker_brush_d2d(int pink)
{
    int idx = pink ? 1 : 0;
    const int cell = 20;
    const int sz = cell * 2;
    uint8_t tile[40 * 40 * 4];
    COLORREF c_base  = pink ? RGB(254, 249, 250) : RGB(252, 250, 242);
    COLORREF c_mid   = pink ? RGB(252, 212, 224) : RGB(206, 234, 252);
    COLORREF c_cross = pink ? RGB(244, 178, 200) : RGB(168, 214, 246);
    int y, x;
    D2D1_SIZE_U bsz;
    D2D1_BITMAP_PROPERTIES bprops;
    D2D1_BITMAP_BRUSH_PROPERTIES bbprops;
    ID2D1Bitmap *tile_bmp = NULL;
    HRESULT hr;

    if (g_br_checker[idx])
        return g_br_checker[idx];
    if (!g_rt)
        return NULL;

    for (y = 0; y < sz; y++) {
        for (x = 0; x < sz; x++) {
            int gx = (x >= cell) ? 1 : 0;
            int gy = (y >= cell) ? 1 : 0;
            COLORREF c = (gx == 0 && gy == 0) ? c_base
                       : (gx == 1 && gy == 1) ? c_cross
                                              : c_mid;
            uint8_t *p = tile + ((size_t)y * (size_t)sz + (size_t)x) * 4u;
            p[0] = GetBValue(c);
            p[1] = GetGValue(c);
            p[2] = GetRValue(c);
            p[3] = 255;
        }
    }

    bsz.width = (UINT32)sz;
    bsz.height = (UINT32)sz;
    memset(&bprops, 0, sizeof(bprops));
    bprops.pixelFormat.format = DXGI_FORMAT_B8G8R8A8_UNORM;
    bprops.pixelFormat.alphaMode = D2D1_ALPHA_MODE_IGNORE;
    bprops.dpiX = 96.0f;
    bprops.dpiY = 96.0f;

    hr = ID2D1HwndRenderTarget_CreateBitmap(g_rt, bsz, tile, (UINT32)(sz * 4), &bprops, &tile_bmp);
    if (FAILED(hr) || !tile_bmp)
        return NULL;

    bbprops.extendModeX = D2D1_EXTEND_MODE_WRAP;
    bbprops.extendModeY = D2D1_EXTEND_MODE_WRAP;
    bbprops.interpolationMode = D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR;
    hr = g_rt->lpVtbl->Base.CreateBitmapBrush((ID2D1RenderTarget *)g_rt, tile_bmp, &bbprops, NULL, &g_br_checker[idx]);
    ID2D1Bitmap_Release(tile_bmp);
    if (FAILED(hr) || !g_br_checker[idx]) {
        g_br_checker[idx] = NULL;
        return NULL;
    }
    return g_br_checker[idx];
}

static ID2D1Bitmap *ensure_backdrop_bitmap_d2d(HBITMAP hbm_bg)
{
    BITMAP bm;
    BITMAPINFO bmi;
    HDC hdc;
    uint8_t *buf;
    D2D1_SIZE_U bsz;
    D2D1_BITMAP_PROPERTIES bprops;
    HRESULT hr;

    if (!hbm_bg || !g_rt)
        return NULL;
    if (g_bg_bmp && g_bg_hbm == hbm_bg)
        return g_bg_bmp;

    d2d_renderer_invalidate_backdrop();
    memset(&bm, 0, sizeof(bm));
    if (GetObjectW(hbm_bg, sizeof(bm), &bm) != (int)sizeof(bm) ||
        bm.bmWidth <= 0 || bm.bmHeight <= 0) {
        return NULL;
    }

    buf = (uint8_t *)malloc((size_t)bm.bmWidth * (size_t)bm.bmHeight * 4u);
    if (!buf)
        return NULL;

    memset(&bmi, 0, sizeof(bmi));
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = bm.bmWidth;
    bmi.bmiHeader.biHeight = -bm.bmHeight; /* top-down BGRA */
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    hdc = GetDC(NULL);
    if (!hdc || !GetDIBits(hdc, hbm_bg, 0, (UINT)bm.bmHeight, buf, &bmi, DIB_RGB_COLORS)) {
        if (hdc) ReleaseDC(NULL, hdc);
        free(buf);
        return NULL;
    }
    ReleaseDC(NULL, hdc);

    bsz.width = (UINT32)bm.bmWidth;
    bsz.height = (UINT32)bm.bmHeight;
    memset(&bprops, 0, sizeof(bprops));
    bprops.pixelFormat.format = DXGI_FORMAT_B8G8R8A8_UNORM;
    bprops.pixelFormat.alphaMode = D2D1_ALPHA_MODE_IGNORE;
    bprops.dpiX = 96.0f;
    bprops.dpiY = 96.0f;

    hr = ID2D1HwndRenderTarget_CreateBitmap(
        g_rt, bsz, buf, (UINT32)(bm.bmWidth * 4), &bprops, &g_bg_bmp);
    free(buf);
    if (FAILED(hr) || !g_bg_bmp) {
        g_bg_bmp = NULL;
        return NULL;
    }
    g_bg_hbm = hbm_bg;
    return g_bg_bmp;
}

int d2d_renderer_draw(
    HWND hwnd,
    int cw, int ch,
    const uint8_t *bgr24,
    int iw, int ih, int stride,
    uint64_t img_ver,
    int dx, int dy, int dw, int dh,
    COLORREF bg_rgb,
    int bg_mode,
    HBITMAP hbm_bg)
{
    D2D1_COLOR_F bg;
    D2D1_RECT_F full_r, dst_r;
    ID2D1BitmapBrush *chk_br = NULL;
    ID2D1Bitmap *cap_bmp = NULL;
    HRESULT hr;

    if (!hwnd || cw <= 0 || ch <= 0 || !bgr24 || iw <= 0 || ih <= 0 || dw <= 0 || dh <= 0)
        return 0;

    if (!ensure_render_target(hwnd, cw, ch))
        return 0;
    if (!ensure_bitmap(bgr24, iw, ih, stride, img_ver))
        return 0;

    if (bg_mode == D2D_BG_CHECKER_BLUE || bg_mode == D2D_BG_CHECKER_PINK)
        chk_br = ensure_checker_brush_d2d(bg_mode == D2D_BG_CHECKER_PINK);
    else if (bg_mode == D2D_BG_CAPTURE && hbm_bg)
        cap_bmp = ensure_backdrop_bitmap_d2d(hbm_bg);

    bg.r = (float)GetRValue(bg_rgb) / 255.0f;
    bg.g = (float)GetGValue(bg_rgb) / 255.0f;
    bg.b = (float)GetBValue(bg_rgb) / 255.0f;
    bg.a = 1.0f;

    full_r.left   = 0.0f;
    full_r.top    = 0.0f;
    full_r.right  = (float)cw;
    full_r.bottom = (float)ch;

    dst_r.left   = (float)dx;
    dst_r.top    = (float)dy;
    dst_r.right  = (float)(dx + dw);
    dst_r.bottom = (float)(dy + dh);

    ID2D1HwndRenderTarget_BeginDraw(g_rt);
    if (chk_br) {
        ID2D1HwndRenderTarget_FillRectangle(g_rt, &full_r, (ID2D1Brush *)chk_br);
    } else if (cap_bmp) {
        ID2D1HwndRenderTarget_DrawBitmap(
            g_rt, cap_bmp, &full_r, 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR, NULL);
    } else {
        ID2D1HwndRenderTarget_Clear(g_rt, &bg);
    }
    ID2D1HwndRenderTarget_DrawBitmap(
        g_rt, g_bmp, &dst_r, 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR, NULL);
    hr = ID2D1HwndRenderTarget_EndDraw(g_rt, NULL, NULL);

    if (hr == (HRESULT)0x8899000C /* D2DERR_RECREATE_TARGET */) {
        d2d_renderer_discard_target();
        return 0;
    }
    return SUCCEEDED(hr) ? 1 : 0;
}
