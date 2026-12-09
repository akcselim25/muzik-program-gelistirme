#ifndef D2D_UI_H
#define D2D_UI_H

#define COBJMACROS
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <d2d1.h>
#include <dwrite.h>
#include <stdint.h>

typedef enum {
    D2D_FONT_HERO = 0,     // 26px Bold (Bölüm / Kitaplık başlığı)
    D2D_FONT_H2,           // 18px Bold (Alt bölüm başlıkları)
    D2D_FONT_TITLE,        // 14px SemiBold (Kart / oynatıcı parça adı)
    D2D_FONT_BODY,         // 13.5px Regular (Liste satırı başlığı)
    D2D_FONT_BODY_BOLD,    // 13.5px SemiBold (Menü seçili / aktif parça)
    D2D_FONT_SUB,          // 12px Regular (Sanatçı / alt bilgi)
    D2D_FONT_MICRO,        // 10.5px Bold (Rozetler & etiketler)
    D2D_FONT_TIME,         // 11.5px Medium (Süre / sayaç)
    D2D_FONT_COUNT
} D2DUiFont;

typedef enum {
    D2D_ICON_NONE = 0,
    D2D_ICON_LIB,
    D2D_ICON_LIB_FILLED,
    D2D_ICON_SEARCH,
    D2D_ICON_FRIENDS,
    D2D_ICON_FOLDER,
    D2D_ICON_IMPORT,
    D2D_ICON_EXPORT,
    D2D_ICON_SETTINGS,
    D2D_ICON_MORE,
    D2D_ICON_REFRESH,
    D2D_ICON_CLEAR,
    D2D_ICON_CHECK,
    D2D_ICON_PLAY,
    D2D_ICON_PAUSE,
    D2D_ICON_PREV,
    D2D_ICON_NEXT,
    D2D_ICON_SHUFFLE,
    D2D_ICON_REPEAT,
    D2D_ICON_REPEAT_ONE,
    D2D_ICON_SPEAKER,
    D2D_ICON_SPEAKER_MUTE,
    D2D_ICON_MUSIC_NOTE,
    D2D_ICON_LOGO_AURNS,
    D2D_ICON_WIN_MIN,
    D2D_ICON_WIN_MAX,
    D2D_ICON_WIN_RESTORE,
    D2D_ICON_WIN_CLOSE,
    D2D_ICON_BACK,
    D2D_ICON_SIDEBAR_TOGGLE,
    D2D_ICON_SUN,
    D2D_ICON_MOON
} D2DUiIcon;

static inline D2D1_COLOR_F D2D_RGBA(uint8_t r, uint8_t g, uint8_t b, float a) {
    D2D1_COLOR_F c;
    c.r = (float)r / 255.0f;
    c.g = (float)g / 255.0f;
    c.b = (float)b / 255.0f;
    c.a = a;
    return c;
}

static inline D2D1_COLOR_F D2D_RGB(uint8_t r, uint8_t g, uint8_t b) {
    return D2D_RGBA(r, g, b, 1.0f);
}

BOOL D2D_Init(HWND hWnd, int dpi);
void D2D_SetDpi(int dpi);
void D2D_TrimMemory(void);
void D2D_Shutdown(void);

BOOL D2D_BeginFrame(HWND hWnd, int width, int height, HDC hTargetDC);
void D2D_EndFrame(void);

void D2D_Clear(D2D1_COLOR_F color);
void D2D_FillRect(float x, float y, float w, float h, D2D1_COLOR_F color);
void D2D_FillRoundRect(float x, float y, float w, float h, float radius, D2D1_COLOR_F color);
void D2D_DrawRoundRect(float x, float y, float w, float h, float radius, D2D1_COLOR_F color, float strokeW);
void D2D_FillCircle(float cx, float cy, float r, D2D1_COLOR_F color);
void D2D_DrawLine(float x1, float y1, float x2, float y2, D2D1_COLOR_F color, float strokeW);
void D2D_FillGradientVRounded(float x, float y, float w, float h, float radius, D2D1_COLOR_F topColor, D2D1_COLOR_F bottomColor);

void D2D_PushClip(float x, float y, float w, float h);
void D2D_PopClip(void);

void D2D_DrawText(const wchar_t *text,
                  float x, float y, float w, float h,
                  D2DUiFont fontId,
                  D2D1_COLOR_F color,
                  DWRITE_TEXT_ALIGNMENT hAlign,
                  DWRITE_PARAGRAPH_ALIGNMENT vAlign,
                  BOOL ellipsis);

void D2D_DrawTextWrap(const wchar_t *text,
                      float x, float y, float w, float h,
                      D2DUiFont fontId,
                      D2D1_COLOR_F color,
                      DWRITE_TEXT_ALIGNMENT hAlign,
                      DWRITE_PARAGRAPH_ALIGNMENT vAlign);

float D2D_MeasureTextWidth(const wchar_t *text, D2DUiFont fontId, float maxW, float maxH);

void D2D_DrawIcon(D2DUiIcon icon, float cx, float cy, float size, D2D1_COLOR_F color);

typedef struct {
    ID2D1Bitmap *d2d;
    UINT         w;
    UINT         h;
} D2DUiBitmap;

D2DUiBitmap* D2D_CreateBitmapFromFile(const wchar_t *filePath);
D2DUiBitmap* D2D_CreateBitmapFromMemory(const void *bytes, size_t len);
void         D2D_FreeBitmap(D2DUiBitmap *bmp);
void         D2D_DrawBitmapSquareCrop(const D2DUiBitmap *bmp, float x, float y, float w, float h, float radius, float opacity);

#endif // D2D_UI_H
