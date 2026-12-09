#ifndef STREAM_PROXY_H
#define STREAM_PROXY_H

#include <windows.h>

// Yerel 127.0.0.1 HTTP Range akış vekilini hazırlar (yalnızca ilk çevrimiçi çalmada tembel başlar)
BOOL StreamProxy_SetTarget(
    const wchar_t *upstreamUrl,
    const wchar_t *userAgent,
    LONGLONG contentLength,
    const wchar_t *ext,
    wchar_t *outLocalUrl,
    int outLocalUrlCap
);

// Devam eden çevrimiçi akış transferlerini anında keser (yerel parçaya geçişte veya durdurmada)
void StreamProxy_CancelActive(void);

// Uygulama kapanırken yerel akış vekilini ve soketleri temizler
void StreamProxy_Shutdown(void);

// Birim testler için HTTP Range başlığı ayrıştırıcı yardımcısı
BOOL StreamProxy_ParseRangeHeader(const char *httpReq, LONGLONG totalLen, LONGLONG *outStart, LONGLONG *outEnd, BOOL *outHasRange);

#endif // STREAM_PROXY_H
