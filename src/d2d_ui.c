#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <initguid.h>
#include "d2d_ui.h"
#include <wincodec.h>
#include <stdio.h>
#include <math.h>

IStream* WINAPI SHCreateMemStream(const BYTE *pInit, UINT cbInit);

#ifndef D2D1_TEXT_ANTIALIAS_MODE_CLEARTYPE
#define D2D1_TEXT_ANTIALIAS_MODE_CLEARTYPE 1
#endif
#ifndef D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE
#define D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE 2
#endif

static ID2D1Factory           *g_d2dFac    = NULL;
static IDWriteFactory         *g_dwFac     = NULL;
static IWICImagingFactory     *g_wicFac    = NULL;
static ID2D1DCRenderTarget    *g_dcRt      = NULL;
static ID2D1RenderTarget      *g_rt        = NULL;
static ID2D1RenderTarget      *g_activeRt  = NULL;

static ID2D1SolidColorBrush   *g_brush     = NULL;
static ID2D1StrokeStyle       *g_roundStroke = NULL;

static HDC                     g_backDC    = NULL;
static HBITMAP                 g_backBmp   = NULL;
static HBITMAP                 g_backOld   = NULL;
static int                     g_backW     = 0;
static int                     g_backH     = 0;
static HDC                     g_presentDC = NULL;

static IDWriteTextFormat      *g_fonts[D2D_FONT_COUNT] = {0};
static IDWriteInlineObject    *g_ellipsis[D2D_FONT_COUNT] = {0};

static int   g_uiDpi      = 96;
static wchar_t g_fontName[64] = L"Segoe UI";

static void DetectPreferredFont(void) {
    wcscpy(g_fontName, L"Segoe UI");
    if (!g_dwFac) return;
    IDWriteFontCollection *fc = NULL;
    if (SUCCEEDED(IDWriteFactory_GetSystemFontCollection(g_dwFac, &fc, FALSE)) && fc) {
        UINT32 idx = 0;
        BOOL exists = FALSE;
        if (SUCCEEDED(IDWriteFontCollection_FindFamilyName(fc, L"Segoe UI Variable Text", &idx, &exists)) && exists) {
            wcscpy(g_fontName, L"Segoe UI Variable Text");
        }
        IDWriteFontCollection_Release(fc);
    }
}

static void ReleaseFonts(void) {
    for (int i = 0; i < D2D_FONT_COUNT; i++) {
        if (g_ellipsis[i]) { IDWriteInlineObject_Release(g_ellipsis[i]); g_ellipsis[i] = NULL; }
        if (g_fonts[i])    { IDWriteTextFormat_Release(g_fonts[i]);      g_fonts[i]    = NULL; }
    }
}

static void CreateFontsForDpi(int dpi) {
    ReleaseFonts();
    if (!g_dwFac) return;
    if (dpi <= 0) dpi = 96;
    float s = (float)dpi / 96.0f;

    struct { float px; DWRITE_FONT_WEIGHT w; } defs[D2D_FONT_COUNT] = {
        { 26.0f, DWRITE_FONT_WEIGHT_BOLD },      // HERO
        { 18.0f, DWRITE_FONT_WEIGHT_BOLD },      // H2
        { 15.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD }, // TITLE
        { 14.0f, DWRITE_FONT_WEIGHT_NORMAL },    // BODY
        { 14.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD }, // BODY_BOLD
        { 12.5f, DWRITE_FONT_WEIGHT_NORMAL },    // SUB
        { 11.0f, DWRITE_FONT_WEIGHT_BOLD },      // MICRO
        { 12.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD }  // TIME
    };

    for (int i = 0; i < D2D_FONT_COUNT; i++) {
        IDWriteTextFormat *tf = NULL;
        if (SUCCEEDED(IDWriteFactory_CreateTextFormat(
                g_dwFac, g_fontName, NULL,
                defs[i].w, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
                defs[i].px * s, L"tr-TR", &tf)) && tf) {
            IDWriteTextFormat_SetWordWrapping(tf, DWRITE_WORD_WRAPPING_NO_WRAP);
            IDWriteInlineObject *el = NULL;
            IDWriteFactory_CreateEllipsisTrimmingSign(g_dwFac, tf, &el);
            g_fonts[i] = tf;
            g_ellipsis[i] = el;
        }
    }
}

static void FreeBackbufferDC(void) {
    if (g_backDC) {
        if (g_backOld) { SelectObject(g_backDC, g_backOld); g_backOld = NULL; }
        if (g_backBmp) { DeleteObject(g_backBmp); g_backBmp = NULL; }
        DeleteDC(g_backDC);
        g_backDC = NULL;
    }
    g_backW = 0;
    g_backH = 0;
}

static BOOL EnsureBackbufferDC(HDC refDC, int width, int height) {
    if (width <= 0 || height <= 0) return FALSE;
    if (g_backDC && g_backW == width && g_backH == height) return TRUE;
    FreeBackbufferDC();

    g_backDC = CreateCompatibleDC(refDC);
    if (!g_backDC) return FALSE;

    BITMAPINFO bmi;
    memset(&bmi, 0, sizeof(bmi));
    bmi.bmiHeader.biSize        = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth       = width;
    bmi.bmiHeader.biHeight      = -height;
    bmi.bmiHeader.biPlanes      = 1;
    bmi.bmiHeader.biBitCount    = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void *px = NULL;
    g_backBmp = CreateDIBSection(g_backDC, &bmi, DIB_RGB_COLORS, &px, NULL, 0);
    if (!g_backBmp) {
        FreeBackbufferDC();
        return FALSE;
    }
    g_backOld = (HBITMAP)SelectObject(g_backDC, g_backBmp);
    g_backW = width;
    g_backH = height;
    return TRUE;
}

static BOOL EnsureDCRenderTarget(void) {
    if (!g_d2dFac) return FALSE;
    if (g_dcRt && g_brush) return TRUE;

    if (g_brush) { ID2D1SolidColorBrush_Release(g_brush); g_brush = NULL; }
    if (g_dcRt)  { ID2D1DCRenderTarget_Release(g_dcRt);   g_dcRt  = NULL; }
    g_rt = NULL;

    D2D1_RENDER_TARGET_PROPERTIES rtp = {
        D2D1_RENDER_TARGET_TYPE_SOFTWARE,
        { DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED },
        96.0f, 96.0f,
        D2D1_RENDER_TARGET_USAGE_NONE,
        D2D1_FEATURE_LEVEL_DEFAULT
    };
    if (FAILED(ID2D1Factory_CreateDCRenderTarget(g_d2dFac, &rtp, &g_dcRt)) || !g_dcRt) {
        g_dcRt = NULL;
        return FALSE;
    }
    g_rt = (ID2D1RenderTarget*)g_dcRt;
    g_rt->lpVtbl->SetTextAntialiasMode(g_rt, D2D1_TEXT_ANTIALIAS_MODE_CLEARTYPE);
    if (g_dwFac) {
        IDWriteRenderingParams *rp = NULL;
        if (SUCCEEDED(IDWriteFactory_CreateCustomRenderingParams(
                g_dwFac, 1.8f, 0.45f, 1.0f,
                DWRITE_PIXEL_GEOMETRY_RGB,
                DWRITE_RENDERING_MODE_CLEARTYPE_NATURAL_SYMMETRIC, &rp)) && rp) {
            g_rt->lpVtbl->SetTextRenderingParams(g_rt, rp);
            IDWriteRenderingParams_Release(rp);
        }
    }

    D2D1_COLOR_F white = { 1.0f, 1.0f, 1.0f, 1.0f };
    if (FAILED(g_rt->lpVtbl->CreateSolidColorBrush(g_rt, &white, NULL, &g_brush)) || !g_brush) {
        ID2D1DCRenderTarget_Release(g_dcRt);
        g_dcRt = NULL;
        g_rt = NULL;
        return FALSE;
    }
    return TRUE;
}

static BOOL EnsureWicFactory(void) {
    if (g_wicFac) return TRUE;
    CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER, &IID_IWICImagingFactory, (void**)&g_wicFac);
    return (g_wicFac != NULL);
}

BOOL D2D_Init(HWND hWnd, int dpi) {
    (void)hWnd;
    g_uiDpi = (dpi > 0) ? dpi : 96;

    if (!g_d2dFac) {
        HRESULT hr = D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &IID_ID2D1Factory, NULL, (void**)&g_d2dFac);
        if (FAILED(hr) || !g_d2dFac) return FALSE;
    }
    if (!g_dwFac) {
        DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, &IID_IDWriteFactory, (IUnknown**)&g_dwFac);
        DetectPreferredFont();
    }
    if (!g_roundStroke && g_d2dFac) {
        D2D1_STROKE_STYLE_PROPERTIES ssp = {
            D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND,
            D2D1_LINE_JOIN_ROUND, 10.0f, D2D1_DASH_STYLE_SOLID, 0.0f
        };
        ID2D1Factory_CreateStrokeStyle(g_d2dFac, &ssp, NULL, 0, &g_roundStroke);
    }
    CreateFontsForDpi(g_uiDpi);
    EnsureDCRenderTarget();
    return (g_dcRt != NULL);
}

void D2D_SetDpi(int dpi) {
    if (dpi <= 0 || dpi == g_uiDpi) return;
    g_uiDpi = dpi;
    CreateFontsForDpi(dpi);
}

void D2D_TrimMemory(void) {
    FreeBackbufferDC();
    if (g_wicFac) {
        IWICImagingFactory_Release(g_wicFac);
        g_wicFac = NULL;
    }
}

void D2D_Shutdown(void) {
    ReleaseFonts();
    FreeBackbufferDC();
    if (g_brush)       { ID2D1SolidColorBrush_Release(g_brush);       g_brush = NULL; }
    if (g_dcRt)        { ID2D1DCRenderTarget_Release(g_dcRt);         g_dcRt = NULL; }
    if (g_roundStroke) { ID2D1StrokeStyle_Release(g_roundStroke);     g_roundStroke = NULL; }
    if (g_wicFac)      { IWICImagingFactory_Release(g_wicFac);        g_wicFac = NULL; }
    if (g_dwFac)       { IDWriteFactory_Release(g_dwFac);             g_dwFac = NULL; }
    if (g_d2dFac)      { ID2D1Factory_Release(g_d2dFac);              g_d2dFac = NULL; }
    g_rt = NULL;
    g_activeRt = NULL;
}

static ID2D1SolidColorBrush* GetActiveBrush(D2D1_COLOR_F color) {
    if (g_brush) ID2D1SolidColorBrush_SetColor(g_brush, &color);
    return g_brush;
}

BOOL D2D_BeginFrame(HWND hWnd, int width, int height, HDC hTargetDC) {
    (void)hWnd;
    if (width <= 0 || height <= 0 || !hTargetDC) return FALSE;
    if (!EnsureDCRenderTarget()) return FALSE;
    if (!EnsureBackbufferDC(hTargetDC, width, height)) return FALSE;

    RECT rc = { 0, 0, width, height };
    if (FAILED(ID2D1DCRenderTarget_BindDC(g_dcRt, g_backDC, &rc))) return FALSE;

    g_presentDC = hTargetDC;
    g_activeRt = g_rt;
    g_activeRt->lpVtbl->BeginDraw(g_activeRt);
    return TRUE;
}

void D2D_EndFrame(void) {
    if (!g_activeRt) return;
    HRESULT hr = g_activeRt->lpVtbl->EndDraw(g_activeRt, NULL, NULL);
    if (SUCCEEDED(hr) && g_presentDC && g_backDC) {
        BitBlt(g_presentDC, 0, 0, g_backW, g_backH, g_backDC, 0, 0, SRCCOPY);
    } else if (hr == (HRESULT)D2DERR_RECREATE_TARGET) {
        if (g_brush) { ID2D1SolidColorBrush_Release(g_brush); g_brush = NULL; }
        if (g_dcRt)  { ID2D1DCRenderTarget_Release(g_dcRt);   g_dcRt  = NULL; }
        g_rt = NULL;
    }
    g_activeRt = NULL;
    g_presentDC = NULL;
}

void D2D_Clear(D2D1_COLOR_F color) {
    if (!g_activeRt) return;
    g_activeRt->lpVtbl->Clear(g_activeRt, &color);
}

void D2D_FillRect(float x, float y, float w, float h, D2D1_COLOR_F color) {
    if (!g_activeRt || w <= 0.0f || h <= 0.0f || color.a <= 0.001f) return;
    ID2D1SolidColorBrush *b = GetActiveBrush(color);
    if (!b) return;
    D2D1_RECT_F rc = { x, y, x + w, y + h };
    g_activeRt->lpVtbl->FillRectangle(g_activeRt, &rc, (ID2D1Brush*)b);
}

void D2D_FillRoundRect(float x, float y, float w, float h, float radius, D2D1_COLOR_F color) {
    if (!g_activeRt || w <= 0.0f || h <= 0.0f || color.a <= 0.001f) return;
    ID2D1SolidColorBrush *b = GetActiveBrush(color);
    if (!b) return;
    D2D1_ROUNDED_RECT rr = { { x, y, x + w, y + h }, radius, radius };
    g_activeRt->lpVtbl->FillRoundedRectangle(g_activeRt, &rr, (ID2D1Brush*)b);
}

void D2D_DrawRoundRect(float x, float y, float w, float h, float radius, D2D1_COLOR_F color, float strokeW) {
    if (!g_activeRt || w <= 0.0f || h <= 0.0f || color.a <= 0.001f) return;
    ID2D1SolidColorBrush *b = GetActiveBrush(color);
    if (!b) return;
    float ins = strokeW * 0.5f;
    D2D1_ROUNDED_RECT rr = { { x + ins, y + ins, x + w - ins, y + h - ins }, radius, radius };
    g_activeRt->lpVtbl->DrawRoundedRectangle(g_activeRt, &rr, (ID2D1Brush*)b, strokeW, NULL);
}

void D2D_FillCircle(float cx, float cy, float r, D2D1_COLOR_F color) {
    if (!g_activeRt || r <= 0.0f || color.a <= 0.001f) return;
    ID2D1SolidColorBrush *b = GetActiveBrush(color);
    if (!b) return;
    D2D1_ELLIPSE el = { { cx, cy }, r, r };
    g_activeRt->lpVtbl->FillEllipse(g_activeRt, &el, (ID2D1Brush*)b);
}

static void D2D_DrawCircle(float cx, float cy, float r, D2D1_COLOR_F color, float strokeW) {
    if (!g_activeRt || r <= 0.0f || color.a <= 0.001f) return;
    ID2D1SolidColorBrush *b = GetActiveBrush(color);
    if (!b) return;
    D2D1_ELLIPSE el = { { cx, cy }, r, r };
    g_activeRt->lpVtbl->DrawEllipse(g_activeRt, &el, (ID2D1Brush*)b, strokeW, g_roundStroke);
}

void D2D_DrawLine(float x1, float y1, float x2, float y2, D2D1_COLOR_F color, float strokeW) {
    if (!g_activeRt || color.a <= 0.001f) return;
    ID2D1SolidColorBrush *b = GetActiveBrush(color);
    if (!b) return;
    D2D1_POINT_2F p1 = { x1, y1 }, p2 = { x2, y2 };
    g_activeRt->lpVtbl->DrawLine(g_activeRt, p1, p2, (ID2D1Brush*)b, strokeW, g_roundStroke);
}

void D2D_FillGradientVRounded(float x, float y, float w, float h, float radius, D2D1_COLOR_F topColor, D2D1_COLOR_F bottomColor) {
    if (!g_activeRt || w <= 0.0f || h <= 0.0f) return;
    D2D1_GRADIENT_STOP stops[2] = { { 0.0f, topColor }, { 1.0f, bottomColor } };
    ID2D1GradientStopCollection *gsc = NULL;
    if (FAILED(g_activeRt->lpVtbl->CreateGradientStopCollection(g_activeRt, stops, 2, D2D1_GAMMA_2_2, D2D1_EXTEND_MODE_CLAMP, &gsc)) || !gsc) {
        return;
    }
    D2D1_LINEAR_GRADIENT_BRUSH_PROPERTIES lgp = { { x, y }, { x, y + h } };
    ID2D1LinearGradientBrush *lgb = NULL;
    if (SUCCEEDED(g_activeRt->lpVtbl->CreateLinearGradientBrush(g_activeRt, &lgp, NULL, gsc, &lgb)) && lgb) {
        D2D1_ROUNDED_RECT rr = { { x, y, x + w, y + h }, radius, radius };
        g_activeRt->lpVtbl->FillRoundedRectangle(g_activeRt, &rr, (ID2D1Brush*)lgb);
        ID2D1LinearGradientBrush_Release(lgb);
    }
    ID2D1GradientStopCollection_Release(gsc);
}

void D2D_PushClip(float x, float y, float w, float h) {
    if (!g_activeRt) return;
    D2D1_RECT_F rc = { x, y, x + w, y + h };
    g_activeRt->lpVtbl->PushAxisAlignedClip(g_activeRt, &rc, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
}

void D2D_PopClip(void) {
    if (!g_activeRt) return;
    g_activeRt->lpVtbl->PopAxisAlignedClip(g_activeRt);
}

static void D2D_DrawTextInternal(const wchar_t *text,
                                 float x, float y, float w, float h,
                                 D2DUiFont fontId,
                                 D2D1_COLOR_F color,
                                 DWRITE_TEXT_ALIGNMENT hAlign,
                                 DWRITE_PARAGRAPH_ALIGNMENT vAlign,
                                 BOOL ellipsis,
                                 BOOL wrap) {
    if (!g_activeRt || !text || !text[0] || w <= 1.0f || h <= 1.0f) return;
    if (fontId < 0 || fontId >= D2D_FONT_COUNT || !g_fonts[fontId]) return;
    ID2D1SolidColorBrush *b = GetActiveBrush(color);
    if (!b) return;

    IDWriteTextFormat *tf = g_fonts[fontId];
    IDWriteTextFormat_SetWordWrapping(tf, wrap ? DWRITE_WORD_WRAPPING_WRAP : DWRITE_WORD_WRAPPING_NO_WRAP);
    IDWriteTextFormat_SetTextAlignment(tf, hAlign);
    IDWriteTextFormat_SetParagraphAlignment(tf, vAlign);
    DWRITE_TRIMMING trim = { (ellipsis && !wrap) ? DWRITE_TRIMMING_GRANULARITY_CHARACTER : DWRITE_TRIMMING_GRANULARITY_NONE, 0, 0 };
    IDWriteTextFormat_SetTrimming(tf, &trim, (ellipsis && !wrap) ? g_ellipsis[fontId] : NULL);

    UINT32 len = (UINT32)wcslen(text);
    D2D1_RECT_F rc = { x, y, x + w, y + h };
    g_activeRt->lpVtbl->DrawText(g_activeRt, text, len, tf, &rc, (ID2D1Brush*)b,
                                 D2D1_DRAW_TEXT_OPTIONS_CLIP, DWRITE_MEASURING_MODE_NATURAL);
    if (wrap) {
        IDWriteTextFormat_SetWordWrapping(tf, DWRITE_WORD_WRAPPING_NO_WRAP);
    }
}

void D2D_DrawText(const wchar_t *text,
                  float x, float y, float w, float h,
                  D2DUiFont fontId,
                  D2D1_COLOR_F color,
                  DWRITE_TEXT_ALIGNMENT hAlign,
                  DWRITE_PARAGRAPH_ALIGNMENT vAlign,
                  BOOL ellipsis) {
    D2D_DrawTextInternal(text, x, y, w, h, fontId, color, hAlign, vAlign, ellipsis, FALSE);
}

void D2D_DrawTextWrap(const wchar_t *text,
                      float x, float y, float w, float h,
                      D2DUiFont fontId,
                      D2D1_COLOR_F color,
                      DWRITE_TEXT_ALIGNMENT hAlign,
                      DWRITE_PARAGRAPH_ALIGNMENT vAlign) {
    D2D_DrawTextInternal(text, x, y, w, h, fontId, color, hAlign, vAlign, FALSE, TRUE);
}

float D2D_MeasureTextWidth(const wchar_t *text, D2DUiFont fontId, float maxW, float maxH) {
    if (!g_dwFac || !text || !text[0]) return 0.0f;
    if (fontId < 0 || fontId >= D2D_FONT_COUNT || !g_fonts[fontId]) return 0.0f;
    IDWriteTextLayout *layout = NULL;
    UINT32 len = (UINT32)wcslen(text);
    if (FAILED(IDWriteFactory_CreateTextLayout(g_dwFac, text, len, g_fonts[fontId], maxW, maxH, &layout)) || !layout) {
        return 0.0f;
    }
    DWRITE_TEXT_METRICS m = {0};
    IDWriteTextLayout_GetMetrics(layout, &m);
    IDWriteTextLayout_Release(layout);
    return m.widthIncludingTrailingWhitespace;
}

static void FillTriangle(float x0, float y0, float x1, float y1, float x2, float y2, D2D1_COLOR_F color) {
    if (!g_d2dFac || !g_activeRt) return;
    ID2D1SolidColorBrush *b = GetActiveBrush(color);
    if (!b) return;
    ID2D1PathGeometry *pg = NULL;
    if (FAILED(ID2D1Factory_CreatePathGeometry(g_d2dFac, &pg)) || !pg) return;
    ID2D1GeometrySink *sink = NULL;
    if (SUCCEEDED(ID2D1PathGeometry_Open(pg, &sink)) && sink) {
        D2D1_POINT_2F p0 = { x0, y0 }, p1 = { x1, y1 }, p2 = { x2, y2 };
        ID2D1GeometrySink_BeginFigure(sink, p0, D2D1_FIGURE_BEGIN_FILLED);
        ID2D1GeometrySink_AddLine(sink, p1);
        ID2D1GeometrySink_AddLine(sink, p2);
        ID2D1GeometrySink_EndFigure(sink, D2D1_FIGURE_END_CLOSED);
        ID2D1GeometrySink_Close(sink);
        ID2D1GeometrySink_Release(sink);
        g_activeRt->lpVtbl->FillGeometry(g_activeRt, (ID2D1Geometry*)pg, (ID2D1Brush*)b, NULL);
    }
    ID2D1PathGeometry_Release(pg);
}

static void DrawArc(float cx, float cy, float rx, float ry, float aStartDeg, float aEndDeg, D2D1_COLOR_F color, float sw) {
    if (!g_d2dFac || !g_activeRt) return;
    ID2D1SolidColorBrush *b = GetActiveBrush(color);
    if (!b) return;
    float r0 = aStartDeg * (3.14159265f / 180.0f);
    float r1 = aEndDeg   * (3.14159265f / 180.0f);
    D2D1_POINT_2F p0 = { cx + cosf(r0) * rx, cy + sinf(r0) * ry };
    D2D1_POINT_2F p1 = { cx + cosf(r1) * rx, cy + sinf(r1) * ry };
    ID2D1PathGeometry *pg = NULL;
    if (FAILED(ID2D1Factory_CreatePathGeometry(g_d2dFac, &pg)) || !pg) return;
    ID2D1GeometrySink *sink = NULL;
    if (SUCCEEDED(ID2D1PathGeometry_Open(pg, &sink)) && sink) {
        ID2D1GeometrySink_BeginFigure(sink, p0, D2D1_FIGURE_BEGIN_HOLLOW);
        D2D1_ARC_SEGMENT arc = {
            p1, { rx, ry }, 0.0f,
            D2D1_SWEEP_DIRECTION_CLOCKWISE,
            (fabsf(aEndDeg - aStartDeg) > 180.0f) ? D2D1_ARC_SIZE_LARGE : D2D1_ARC_SIZE_SMALL
        };
        ID2D1GeometrySink_AddArc(sink, &arc);
        ID2D1GeometrySink_EndFigure(sink, D2D1_FIGURE_END_OPEN);
        ID2D1GeometrySink_Close(sink);
        ID2D1GeometrySink_Release(sink);
        g_activeRt->lpVtbl->DrawGeometry(g_activeRt, (ID2D1Geometry*)pg, (ID2D1Brush*)b, sw, g_roundStroke);
    }
    ID2D1PathGeometry_Release(pg);
}

void D2D_DrawIcon(D2DUiIcon icon, float cx, float cy, float size, D2D1_COLOR_F color) {
    if (!g_activeRt || icon == D2D_ICON_NONE || size <= 1.0f) return;
    float r = size * 0.5f;
    float sw = (size >= 20.0f) ? 1.85f : 1.55f;
    if (size <= 13.0f) sw = 1.25f;

    switch (icon) {
        case D2D_ICON_LIB:
        case D2D_ICON_LIB_FILLED: {
            float barW = (icon == D2D_ICON_LIB_FILLED) ? size * 0.16f : sw;
            float xL = cx - r * 0.62f;
            float xM = cx - r * 0.16f;
            float xRTop = cx + r * 0.25f;
            float xRBot = cx + r * 0.65f;
            float yT = cy - r * 0.66f;
            float yB = cy + r * 0.66f;
            D2D_DrawLine(xL, yT, xL, yB, color, barW);
            D2D_DrawLine(xM, yT, xM, yB, color, barW);
            D2D_DrawLine(xRTop, yT + r * 0.12f, xRBot, yB, color, barW);
            break;
        }
        case D2D_ICON_SEARCH: {
            float cr = r * 0.56f;
            float ox = cx - r * 0.16f;
            float oy = cy - r * 0.16f;
            D2D_DrawCircle(ox, oy, cr, color, sw);
            D2D_DrawLine(ox + cr * 0.72f, oy + cr * 0.72f, cx + r * 0.72f, cy + r * 0.72f, color, sw * 1.08f);
            break;
        }
        case D2D_ICON_FRIENDS: {
            D2D_DrawCircle(cx - r * 0.28f, cy - r * 0.28f, r * 0.28f, color, sw);
            DrawArc(cx - r * 0.28f, cy + r * 0.62f, r * 0.50f, r * 0.44f, 195.0f, 345.0f, color, sw);
            D2D_DrawCircle(cx + r * 0.36f, cy - r * 0.20f, r * 0.21f, color, sw);
            DrawArc(cx + r * 0.36f, cy + r * 0.54f, r * 0.36f, r * 0.32f, 220.0f, 340.0f, color, sw);
            break;
        }
        case D2D_ICON_FOLDER: {
            ID2D1SolidColorBrush *b = GetActiveBrush(color);
            if (!b || !g_d2dFac) break;
            ID2D1PathGeometry *pg = NULL;
            if (SUCCEEDED(ID2D1Factory_CreatePathGeometry(g_d2dFac, &pg)) && pg) {
                ID2D1GeometrySink *sink = NULL;
                if (SUCCEEDED(ID2D1PathGeometry_Open(pg, &sink)) && sink) {
                    float l = cx - r * 0.76f, ri = cx + r * 0.76f;
                    float t = cy - r * 0.58f, bo = cy + r * 0.60f;
                    D2D1_POINT_2F p0 = { l, t };
                    D2D1_POINT_2F p1 = { cx - r * 0.14f, t };
                    D2D1_POINT_2F p2 = { cx + r * 0.04f, t + r * 0.24f };
                    D2D1_POINT_2F p3 = { ri, t + r * 0.24f };
                    D2D1_POINT_2F p4 = { ri, bo };
                    D2D1_POINT_2F p5 = { l, bo };
                    ID2D1GeometrySink_BeginFigure(sink, p0, D2D1_FIGURE_BEGIN_HOLLOW);
                    ID2D1GeometrySink_AddLine(sink, p1);
                    ID2D1GeometrySink_AddLine(sink, p2);
                    ID2D1GeometrySink_AddLine(sink, p3);
                    ID2D1GeometrySink_AddLine(sink, p4);
                    ID2D1GeometrySink_AddLine(sink, p5);
                    ID2D1GeometrySink_EndFigure(sink, D2D1_FIGURE_END_CLOSED);
                    ID2D1GeometrySink_Close(sink);
                    ID2D1GeometrySink_Release(sink);
                    g_activeRt->lpVtbl->DrawGeometry(g_activeRt, (ID2D1Geometry*)pg, (ID2D1Brush*)b, sw * 0.9f, g_roundStroke);
                }
                ID2D1PathGeometry_Release(pg);
            }
            break;
        }
        case D2D_ICON_IMPORT: {
            D2D_DrawLine(cx, cy - r * 0.72f, cx, cy + r * 0.24f, color, sw);
            D2D_DrawLine(cx - r * 0.34f, cy - r * 0.08f, cx, cy + r * 0.26f, color, sw);
            D2D_DrawLine(cx + r * 0.34f, cy - r * 0.08f, cx, cy + r * 0.26f, color, sw);
            D2D_DrawLine(cx - r * 0.68f, cy + r * 0.32f, cx - r * 0.68f, cy + r * 0.66f, color, sw);
            D2D_DrawLine(cx - r * 0.68f, cy + r * 0.66f, cx + r * 0.68f, cy + r * 0.66f, color, sw);
            D2D_DrawLine(cx + r * 0.68f, cy + r * 0.66f, cx + r * 0.68f, cy + r * 0.32f, color, sw);
            break;
        }
        case D2D_ICON_EXPORT: {
            D2D_DrawLine(cx, cy + r * 0.26f, cx, cy - r * 0.70f, color, sw);
            D2D_DrawLine(cx - r * 0.34f, cy - r * 0.34f, cx, cy - r * 0.70f, color, sw);
            D2D_DrawLine(cx + r * 0.34f, cy - r * 0.34f, cx, cy - r * 0.70f, color, sw);
            D2D_DrawLine(cx - r * 0.68f, cy + r * 0.32f, cx - r * 0.68f, cy + r * 0.66f, color, sw);
            D2D_DrawLine(cx - r * 0.68f, cy + r * 0.66f, cx + r * 0.68f, cy + r * 0.66f, color, sw);
            D2D_DrawLine(cx + r * 0.68f, cy + r * 0.66f, cx + r * 0.68f, cy + r * 0.32f, color, sw);
            break;
        }
        case D2D_ICON_MORE: {
            float dr = size * 0.085f;
            if (dr < 1.3f) dr = 1.3f;
            D2D_FillCircle(cx - r * 0.52f, cy, dr, color);
            D2D_FillCircle(cx, cy, dr, color);
            D2D_FillCircle(cx + r * 0.52f, cy, dr, color);
            break;
        }
        case D2D_ICON_SETTINGS: {
            // Premium 8-dişli mekanik çark ikonu (güneş gibi görünmeyen kalın çark gövdesi + dişler)
            float ringW = size * 0.175f;
            if (ringW < 2.2f) ringW = 2.2f;
            float toothW = size * 0.165f;
            if (toothW < 2.1f) toothW = 2.1f;
            D2D_DrawCircle(cx, cy, r * 0.47f, color, ringW);
            for (int k = 0; k < 8; k++) {
                float a = (float)k * (3.14159265f / 4.0f);
                D2D_DrawLine(cx + cosf(a) * r * 0.56f, cy + sinf(a) * r * 0.56f,
                             cx + cosf(a) * r * 0.80f, cy + sinf(a) * r * 0.80f, color, toothW);
            }
            break;
        }
        case D2D_ICON_REFRESH: {
            DrawArc(cx, cy, r * 0.62f, r * 0.62f, -35.0f, 265.0f, color, sw);
            float tx = cx + cosf(-0.61f) * r * 0.62f;
            float ty = cy + sinf(-0.61f) * r * 0.62f;
            D2D_DrawLine(tx - r * 0.32f, ty - r * 0.04f, tx, ty, color, sw);
            D2D_DrawLine(tx - r * 0.04f, ty - r * 0.34f, tx, ty, color, sw);
            break;
        }
        case D2D_ICON_CLEAR:
        case D2D_ICON_WIN_CLOSE: {
            float d = (icon == D2D_ICON_WIN_CLOSE) ? r * 0.60f : r * 0.48f;
            float w = (icon == D2D_ICON_WIN_CLOSE) ? 1.35f : sw;
            D2D_DrawLine(cx - d, cy - d, cx + d, cy + d, color, w);
            D2D_DrawLine(cx + d, cy - d, cx - d, cy + d, color, w);
            break;
        }
        case D2D_ICON_CHECK: {
            D2D_DrawLine(cx - r * 0.52f, cy + r * 0.04f, cx - r * 0.14f, cy + r * 0.44f, color, sw * 1.15f);
            D2D_DrawLine(cx - r * 0.14f, cy + r * 0.44f, cx + r * 0.56f, cy - r * 0.38f, color, sw * 1.15f);
            break;
        }
        case D2D_ICON_PLAY: {
            float ox = cx + r * 0.08f;
            FillTriangle(ox - r * 0.44f, cy - r * 0.56f,
                         ox + r * 0.58f, cy,
                         ox - r * 0.44f, cy + r * 0.56f, color);
            break;
        }
        case D2D_ICON_PAUSE: {
            float bw = r * 0.24f;
            if (bw < 2.2f) bw = 2.2f;
            float bh = r * 1.06f;
            float gap = r * 0.22f;
            D2D_FillRoundRect(cx - gap - bw, cy - bh * 0.5f, bw, bh, 1.2f, color);
            D2D_FillRoundRect(cx + gap,      cy - bh * 0.5f, bw, bh, 1.2f, color);
            break;
        }
        case D2D_ICON_PREV: {
            float barW = (size * 0.11f < 2.0f) ? 2.0f : size * 0.11f;
            D2D_FillRoundRect(cx - r * 0.58f, cy - r * 0.48f, barW, r * 0.96f, 1.0f, color);
            FillTriangle(cx + r * 0.54f, cy - r * 0.48f,
                         cx - r * 0.28f, cy,
                         cx + r * 0.54f, cy + r * 0.48f, color);
            break;
        }
        case D2D_ICON_NEXT: {
            float barW = (size * 0.11f < 2.0f) ? 2.0f : size * 0.11f;
            D2D_FillRoundRect(cx + r * 0.58f - barW, cy - r * 0.48f, barW, r * 0.96f, 1.0f, color);
            FillTriangle(cx - r * 0.54f, cy - r * 0.48f,
                         cx + r * 0.28f, cy,
                         cx - r * 0.54f, cy + r * 0.48f, color);
            break;
        }
        case D2D_ICON_SHUFFLE: {
            float l = cx - r * 0.68f, ri = cx + r * 0.64f;
            float t = cy - r * 0.42f, bo = cy + r * 0.42f;
            D2D_DrawLine(l, t, cx - r * 0.24f, t, color, sw);
            D2D_DrawLine(cx - r * 0.24f, t, cx + r * 0.24f, bo, color, sw);
            D2D_DrawLine(cx + r * 0.24f, bo, ri, bo, color, sw);
            D2D_DrawLine(l, bo, cx - r * 0.24f, bo, color, sw);
            D2D_DrawLine(cx - r * 0.24f, bo, cx + r * 0.24f, t, color, sw);
            D2D_DrawLine(cx + r * 0.24f, t, ri, t, color, sw);
            // Sağ ok uçları
            D2D_DrawLine(ri - r * 0.22f, t - r * 0.18f, ri, t, color, sw);
            D2D_DrawLine(ri - r * 0.22f, t + r * 0.18f, ri, t, color, sw);
            D2D_DrawLine(ri - r * 0.22f, bo - r * 0.18f, ri, bo, color, sw);
            D2D_DrawLine(ri - r * 0.22f, bo + r * 0.18f, ri, bo, color, sw);
            break;
        }
        case D2D_ICON_REPEAT:
        case D2D_ICON_REPEAT_ONE: {
            float l = cx - r * 0.64f, ri = cx + r * 0.64f;
            float t = cy - r * 0.42f, bo = cy + r * 0.42f;
            D2D_DrawLine(l + r * 0.18f, t, ri - r * 0.08f, t, color, sw);
            D2D_DrawLine(ri, t + r * 0.12f, ri, bo - r * 0.18f, color, sw);
            D2D_DrawLine(ri - r * 0.18f, bo, l + r * 0.08f, bo, color, sw);
            D2D_DrawLine(l, bo - r * 0.12f, l, t + r * 0.18f, color, sw);
            D2D_DrawLine(ri - r * 0.24f, t - r * 0.18f, ri - r * 0.04f, t, color, sw);
            D2D_DrawLine(ri - r * 0.24f, t + r * 0.18f, ri - r * 0.04f, t, color, sw);
            D2D_DrawLine(l + r * 0.24f, bo - r * 0.18f, l + r * 0.04f, bo, color, sw);
            D2D_DrawLine(l + r * 0.24f, bo + r * 0.18f, l + r * 0.04f, bo, color, sw);
            if (icon == D2D_ICON_REPEAT_ONE) {
                D2D_DrawLine(cx, cy - r * 0.22f, cx, cy + r * 0.24f, color, sw);
            }
            break;
        }
        case D2D_ICON_SPEAKER:
        case D2D_ICON_SPEAKER_MUTE: {
            float l = cx - r * 0.68f;
            D2D_FillRect(l, cy - r * 0.24f, r * 0.28f, r * 0.48f, color);
            FillTriangle(l + r * 0.18f, cy - r * 0.24f,
                         cx + r * 0.04f, cy - r * 0.56f,
                         cx + r * 0.04f, cy + r * 0.56f, color);
            FillTriangle(l + r * 0.18f, cy + r * 0.24f,
                         l + r * 0.18f, cy - r * 0.24f,
                         cx + r * 0.04f, cy + r * 0.56f, color);
            if (icon == D2D_ICON_SPEAKER) {
                DrawArc(cx + r * 0.08f, cy, r * 0.34f, r * 0.38f, -52.0f, 52.0f, color, sw * 0.9f);
                DrawArc(cx + r * 0.10f, cy, r * 0.60f, r * 0.66f, -52.0f, 52.0f, color, sw * 0.9f);
            } else {
                D2D_DrawLine(cx + r * 0.24f, cy - r * 0.26f, cx + r * 0.68f, cy + r * 0.26f, color, sw);
                D2D_DrawLine(cx + r * 0.68f, cy - r * 0.26f, cx + r * 0.24f, cy + r * 0.26f, color, sw);
            }
            break;
        }
        case D2D_ICON_MUSIC_NOTE: {
            float nx1 = cx - r * 0.32f, nx2 = cx + r * 0.28f;
            float ny1 = cy + r * 0.34f, ny2 = cy + r * 0.24f;
            D2D_DrawLine(nx1 + r * 0.14f, ny1, nx1 + r * 0.14f, cy - r * 0.46f, color, sw);
            D2D_DrawLine(nx2 + r * 0.14f, ny2, nx2 + r * 0.14f, cy - r * 0.56f, color, sw);
            D2D_DrawLine(nx1 + r * 0.14f, cy - r * 0.46f, nx2 + r * 0.14f, cy - r * 0.56f, color, sw * 1.4f);
            D2D_FillCircle(nx1, ny1, r * 0.18f, color);
            D2D_FillCircle(nx2, ny2, r * 0.18f, color);
            break;
        }
        case D2D_ICON_LOGO_AURNS: {
            // Orijinal ΛURNS logosunun düz tepeli keskin geometrik doldurulmuş poligonu
            ID2D1SolidColorBrush *b = GetActiveBrush(color);
            if (!b || !g_d2dFac) break;
            ID2D1PathGeometry *pg = NULL;
            if (SUCCEEDED(ID2D1Factory_CreatePathGeometry(g_d2dFac, &pg)) && pg) {
                ID2D1GeometrySink *sink = NULL;
                if (SUCCEEDED(ID2D1PathGeometry_Open(pg, &sink)) && sink) {
                    D2D1_POINT_2F pts[7] = {
                        { cx - r * 0.16f, cy - r * 0.74f },
                        { cx + r * 0.16f, cy - r * 0.74f },
                        { cx + r * 0.86f, cy + r * 0.76f },
                        { cx + r * 0.44f, cy + r * 0.76f },
                        { cx,             cy - r * 0.14f },
                        { cx - r * 0.44f, cy + r * 0.76f },
                        { cx - r * 0.86f, cy + r * 0.76f }
                    };
                    ID2D1GeometrySink_BeginFigure(sink, pts[0], D2D1_FIGURE_BEGIN_FILLED);
                    for (int k = 1; k < 7; k++) ID2D1GeometrySink_AddLine(sink, pts[k]);
                    ID2D1GeometrySink_EndFigure(sink, D2D1_FIGURE_END_CLOSED);
                    ID2D1GeometrySink_Close(sink);
                    ID2D1GeometrySink_Release(sink);
                    g_activeRt->lpVtbl->FillGeometry(g_activeRt, (ID2D1Geometry*)pg, (ID2D1Brush*)b, NULL);
                    g_activeRt->lpVtbl->DrawGeometry(g_activeRt, (ID2D1Geometry*)pg, (ID2D1Brush*)b, 1.0f, g_roundStroke);
                }
                ID2D1PathGeometry_Release(pg);
            }
            break;
        }
        case D2D_ICON_WIN_MIN: {
            D2D_DrawLine(cx - r * 0.65f, cy, cx + r * 0.65f, cy, color, 1.25f);
            break;
        }
        case D2D_ICON_WIN_MAX: {
            D2D_DrawRoundRect(cx - r * 0.58f, cy - r * 0.58f, r * 1.16f, r * 1.16f, 1.5f, color, 1.25f);
            break;
        }
        case D2D_ICON_WIN_RESTORE: {
            float s2 = r * 0.94f;
            D2D_DrawRoundRect(cx - r * 0.58f, cy - r * 0.34f, s2, s2, 1.2f, color, 1.2f);
            D2D_DrawLine(cx - r * 0.34f, cy - r * 0.58f, cx + r * 0.58f, cy - r * 0.58f, color, 1.2f);
            D2D_DrawLine(cx + r * 0.58f, cy - r * 0.58f, cx + r * 0.58f, cy + r * 0.32f, color, 1.2f);
            break;
        }
        case D2D_ICON_BACK: {
            D2D_DrawLine(cx - r * 0.54f, cy, cx + r * 0.60f, cy, color, sw * 1.15f);
            D2D_DrawLine(cx - r * 0.08f, cy - r * 0.46f, cx - r * 0.58f, cy, color, sw * 1.15f);
            D2D_DrawLine(cx - r * 0.58f, cy, cx - r * 0.08f, cy + r * 0.46f, color, sw * 1.15f);
            break;
        }
        case D2D_ICON_SIDEBAR_TOGGLE: {
            float bw = r * 1.44f, bh = r * 1.22f;
            float lx = cx - bw * 0.5f, ty = cy - bh * 0.5f;
            D2D_DrawRoundRect(lx, ty, bw, bh, r * 0.22f, color, sw);
            D2D_DrawLine(lx + bw * 0.34f, ty + sw * 0.4f, lx + bw * 0.34f, ty + bh - sw * 0.4f, color, sw);
            break;
        }
        case D2D_ICON_SUN: {
            D2D_DrawCircle(cx, cy, r * 0.34f, color, sw);
            for (int k = 0; k < 8; k++) {
                float a = (float)k * (3.14159265f / 4.0f);
                D2D_DrawLine(cx + cosf(a) * r * 0.58f, cy + sinf(a) * r * 0.58f,
                             cx + cosf(a) * r * 0.78f, cy + sinf(a) * r * 0.78f, color, sw);
            }
            break;
        }
        case D2D_ICON_MOON: {
            DrawArc(cx + r * 0.06f, cy, r * 0.54f, r * 0.56f, 45.0f, 305.0f, color, sw * 1.05f);
            DrawArc(cx + r * 0.30f, cy - r * 0.14f, r * 0.36f, r * 0.38f, 115.0f, 250.0f, color, sw * 0.95f);
            break;
        }
        default:
            break;
    }
}

static D2DUiBitmap* BitmapFromWicDecoder(IWICBitmapDecoder *dec) {
    if (!dec || !g_wicFac || !g_rt) return NULL;
    D2DUiBitmap *out = NULL;
    IWICBitmapFrameDecode *frame = NULL;
    if (SUCCEEDED(IWICBitmapDecoder_GetFrame(dec, 0, &frame)) && frame) {
        IWICFormatConverter *conv = NULL;
        if (SUCCEEDED(IWICImagingFactory_CreateFormatConverter(g_wicFac, &conv)) && conv) {
            if (SUCCEEDED(IWICFormatConverter_Initialize(
                    conv, (IWICBitmapSource*)frame,
                    &GUID_WICPixelFormat32bppPBGRA,
                    WICBitmapDitherTypeNone, NULL, 0.0, WICBitmapPaletteTypeCustom))) {
                UINT w = 0, h = 0;
                IWICBitmapSource_GetSize((IWICBitmapSource*)conv, &w, &h);
                if (w > 0 && h > 0) {
                    UINT pitch = w * 4;
                    UINT bufSz = pitch * h;
                    BYTE *pixels = (BYTE*)malloc(bufSz);
                    if (pixels) {
                        if (SUCCEEDED(IWICBitmapSource_CopyPixels((IWICBitmapSource*)conv, NULL, pitch, bufSz, pixels))) {
                            ID2D1Bitmap *d2dBmp = NULL;
                            D2D1_BITMAP_PROPERTIES bp = {
                                { DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED },
                                96.0f, 96.0f
                            };
                            D2D1_SIZE_U bsz = { w, h };
                            if (SUCCEEDED(g_rt->lpVtbl->CreateBitmap(g_rt, bsz, pixels, pitch, &bp, &d2dBmp)) && d2dBmp) {
                                out = (D2DUiBitmap*)calloc(1, sizeof(D2DUiBitmap));
                                if (out) {
                                    out->d2d = d2dBmp;
                                    out->w   = w;
                                    out->h   = h;
                                } else {
                                    ID2D1Bitmap_Release(d2dBmp);
                                }
                            }
                        }
                        free(pixels);
                    }
                }
            }
            IWICFormatConverter_Release(conv);
        }
        IWICBitmapFrameDecode_Release(frame);
    }
    return out;
}

D2DUiBitmap* D2D_CreateBitmapFromFile(const wchar_t *filePath) {
    if (!g_rt || !filePath || !filePath[0] || !EnsureWicFactory()) return NULL;
    IWICBitmapDecoder *dec = NULL;
    if (FAILED(IWICImagingFactory_CreateDecoderFromFilename(
            g_wicFac, filePath, NULL, GENERIC_READ, WICDecodeMetadataCacheOnLoad, &dec)) || !dec) {
        return NULL;
    }
    D2DUiBitmap *bmp = BitmapFromWicDecoder(dec);
    IWICBitmapDecoder_Release(dec);
    return bmp;
}

D2DUiBitmap* D2D_CreateBitmapFromMemory(const void *bytes, size_t len) {
    if (!g_rt || !bytes || len == 0 || !EnsureWicFactory()) return NULL;
    IStream *stm = SHCreateMemStream((const BYTE*)bytes, (UINT)len);
    if (!stm) return NULL;
    IWICBitmapDecoder *dec = NULL;
    D2DUiBitmap *bmp = NULL;
    if (SUCCEEDED(IWICImagingFactory_CreateDecoderFromStream(
            g_wicFac, stm, NULL, WICDecodeMetadataCacheOnLoad, &dec)) && dec) {
        bmp = BitmapFromWicDecoder(dec);
        IWICBitmapDecoder_Release(dec);
    }
    IStream_Release(stm);
    return bmp;
}

void D2D_FreeBitmap(D2DUiBitmap *bmp) {
    if (!bmp) return;
    if (bmp->d2d) ID2D1Bitmap_Release(bmp->d2d);
    free(bmp);
}

void D2D_DrawBitmapSquareCrop(const D2DUiBitmap *bmp, float x, float y, float w, float h, float radius, float opacity) {
    if (!g_activeRt || !bmp || !bmp->d2d || bmp->w == 0 || bmp->h == 0 || w <= 1.0f || h <= 1.0f) return;

    float bw = (float)bmp->w;
    float bh = (float)bmp->h;
    float side = (bw < bh) ? bw : bh;
    float sx = floorf((bw - side) * 0.5f + 0.5f);
    float sy = floorf((bh - side) * 0.5f + 0.5f);
    float dx = floorf(x + 0.5f);
    float dy = floorf(y + 0.5f);
    float dw = floorf(w + 0.5f);
    float dh = floorf(h + 0.5f);
    D2D1_RECT_F src = { sx, sy, sx + side, sy + side };
    D2D1_RECT_F dst = { dx, dy, dx + dw, dy + dh };

    if (radius > 0.5f && g_d2dFac) {
        ID2D1RoundedRectangleGeometry *clipGeom = NULL;
        D2D1_ROUNDED_RECT rr = { dst, radius, radius };
        if (SUCCEEDED(ID2D1Factory_CreateRoundedRectangleGeometry(g_d2dFac, &rr, &clipGeom)) && clipGeom) {
            ID2D1Layer *layer = NULL;
            if (SUCCEEDED(g_activeRt->lpVtbl->CreateLayer(g_activeRt, NULL, &layer)) && layer) {
                D2D1_LAYER_PARAMETERS lp;
                memset(&lp, 0, sizeof(lp));
                lp.contentBounds = dst;
                lp.geometricMask = (ID2D1Geometry*)clipGeom;
                lp.maskAntialiasMode = D2D1_ANTIALIAS_MODE_PER_PRIMITIVE;
                lp.maskTransform._11 = 1.0f;
                lp.maskTransform._22 = 1.0f;
                lp.opacity = opacity;
                lp.layerOptions = D2D1_LAYER_OPTIONS_NONE;
                g_activeRt->lpVtbl->PushLayer(g_activeRt, &lp, layer);
                g_activeRt->lpVtbl->DrawBitmap(g_activeRt, bmp->d2d, &dst, 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR, &src);
                g_activeRt->lpVtbl->PopLayer(g_activeRt);
                ID2D1Layer_Release(layer);
            }
            ID2D1RoundedRectangleGeometry_Release(clipGeom);
            return;
        }
    }

    g_activeRt->lpVtbl->DrawBitmap(g_activeRt, bmp->d2d, &dst, opacity, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR, &src);
}
