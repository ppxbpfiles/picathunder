#define COBJMACROS
#include "d2d_renderer.h"
#include <d2d1.h>
#include <stdlib.h>
#include <string.h>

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

static uint8_t               *g_bgra_scratch = NULL;
static size_t                 g_bgra_cap = 0;

int d2d_renderer_init(void)
{
    PFN_D2D1CreateFactory pCreate;
    HRESULT hr;

    if (g_factory)
        return 1;

    if (!g_hD2D) {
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

void d2d_renderer_discard_target(void)
{
    d2d_renderer_invalidate_image();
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

static int ensure_bitmap(const uint8_t *bgr24, int iw, int ih, int stride, uint64_t img_ver)
{
    size_t need_bytes;
    int y, x;
    D2D1_SIZE_U bsz;
    D2D1_BITMAP_PROPERTIES bprops;
    HRESULT hr;

    if (g_bmp && g_bmp_ver == img_ver && g_bmp_w == iw && g_bmp_h == ih && img_ver != 0)
        return 1;

    d2d_renderer_invalidate_image();

    need_bytes = (size_t)iw * (size_t)ih * 4u;
    if (need_bytes == 0)
        return 0;
    if (need_bytes > g_bgra_cap) {
        uint8_t *nb = (uint8_t *)realloc(g_bgra_scratch, need_bytes);
        if (!nb)
            return 0;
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
        g_rt, bsz, g_bgra_scratch, (UINT32)(iw * 4), &bprops, &g_bmp);
    if (FAILED(hr) || !g_bmp) {
        g_bmp = NULL;
        return 0;
    }

    g_bmp_ver = img_ver;
    g_bmp_w = iw;
    g_bmp_h = ih;
    return 1;
}

int d2d_renderer_draw(
    HWND hwnd,
    int cw, int ch,
    const uint8_t *bgr24,
    int iw, int ih, int stride,
    uint64_t img_ver,
    int dx, int dy, int dw, int dh,
    COLORREF bg_rgb)
{
    D2D1_COLOR_F bg;
    D2D1_RECT_F dst_r;
    HRESULT hr;

    if (!hwnd || cw <= 0 || ch <= 0 || !bgr24 || iw <= 0 || ih <= 0 || dw <= 0 || dh <= 0)
        return 0;

    if (!ensure_render_target(hwnd, cw, ch))
        return 0;
    if (!ensure_bitmap(bgr24, iw, ih, stride, img_ver))
        return 0;

    bg.r = (float)GetRValue(bg_rgb) / 255.0f;
    bg.g = (float)GetGValue(bg_rgb) / 255.0f;
    bg.b = (float)GetBValue(bg_rgb) / 255.0f;
    bg.a = 1.0f;

    dst_r.left   = (float)dx;
    dst_r.top    = (float)dy;
    dst_r.right  = (float)(dx + dw);
    dst_r.bottom = (float)(dy + dh);

    ID2D1HwndRenderTarget_BeginDraw(g_rt);
    ID2D1HwndRenderTarget_Clear(g_rt, &bg);
    ID2D1HwndRenderTarget_DrawBitmap(
        g_rt, g_bmp, &dst_r, 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR, NULL);
    hr = ID2D1HwndRenderTarget_EndDraw(g_rt, NULL, NULL);

    if (hr == (HRESULT)0x8899000C /* D2DERR_RECREATE_TARGET */) {
        d2d_renderer_discard_target();
        return 0;
    }
    return SUCCEEDED(hr) ? 1 : 0;
}
