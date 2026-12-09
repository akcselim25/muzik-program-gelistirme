#ifndef INNERTUBE_H
#define INNERTUBE_H

#include <windows.h>

#define INNERTUBE_UA_DESKTOP    L"Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/126.0.0.0 Safari/537.36"
#define INNERTUBE_UA_VISIONOS   L"Mozilla/5.0 (Macintosh; Intel Mac OS X 15_7_3) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/26.0 Safari/605.1.15"
#define INNERTUBE_UA_IOS        L"com.google.ios.youtube/20.03.02 (iPhone16,2; U; CPU iOS 18_2_1 like Mac OS X;)"
#define INNERTUBE_UA_ANDROID_VR L"com.google.android.apps.youtube.vr.oculus/1.56.21 (Linux; U; Android 12L; eureka-user Build/SQ3A.220605.009.A1) gzip"

typedef struct {
    wchar_t id[64];
    wchar_t title[256];
    wchar_t uploader[128];
    wchar_t url[512];
    int duration;
} InnertubeSearchItem;

typedef struct {
    wchar_t url[8192];
    wchar_t ext[16];
    wchar_t title[256];
    wchar_t userAgent[512];
    int bitrate;
    LONGLONG contentLength;
} InnertubeStreamInfo;

typedef struct {
    wchar_t title[256];
    wchar_t artist[128];
    int durationSec;
} SpotifyTrackItem;

// Arka planda visitorData ve TLS oturumunu onceden isitir
void Innertube_WarmUpAsync(void);

// URL veya 11 haneli metinden YouTube video ID ayiklar
BOOL Innertube_ExtractVideoIdW(const wchar_t *inputSpec, wchar_t *outId, int maxLen);

// "3:45" veya "1:02:05" bicimindeki sure metnini saniyeye cevirir
int Innertube_ParseDurationSeconds(const char *durText);

// Innertube /youtubei/v1/search JSON yanitini ayristirir
int Innertube_ParseSearchJson(const char *jsonText, int jsonLen, InnertubeSearchItem *outItems, int maxItems);

// Innertube /youtubei/v1/player JSON yanitindan en iyi M4A/ses akisini secer
BOOL Innertube_ParsePlayerJson(const char *jsonText, int jsonLen, const wchar_t *ua, InnertubeStreamInfo *outStream);

// Sifir harici arac bagimliligiyla YouTube uzerinde dogrudan arama yapar
int Innertube_Search(const wchar_t *query, InnertubeSearchItem *outItems, int maxItems, volatile LONG *pCancelFlag);

// Sarki adini/sorgusunu hizli onbellekle YouTube 11 haneli ID'ye cozer

// Spotify / metin sorgusunu coklu aday + M4A dogrulamasiyla dogrudan calinabilir akisa cozer
BOOL Innertube_ResolvePlayableStreamForQuery(const wchar_t *query, wchar_t *outVideoId, int idCap,
                                             InnertubeStreamInfo *outStream, volatile LONG *pCancelFlag);

// Sifir harici arac bagimliligiyla en hizli calisan client'tan ses akisi cozer
BOOL Innertube_ResolveAudioStream(const wchar_t *videoId, InnertubeStreamInfo *outStream, volatile LONG *pCancelFlag);

// Siradaki parcayi arka planda ses akis onbellegine onceden cozer
void Innertube_PrefetchAsync(const wchar_t *videoId);

// Spotify / metin tabanli cevrimici parcayi arka planda videoId + akis olarak onceden cozer
void Innertube_PrefetchSearchTitleAsync(const wchar_t *query);

// Bellek ici ses akisi onbelleginden bir video kimligini temizler
void Innertube_InvalidateCachedStream(const wchar_t *videoId);

// Spotify playlist / album / track baglantisini ayristirir (saf, test edilebilir)
BOOL Innertube_ParseSpotifyUrl(const wchar_t *rawUrl, wchar_t *outType, int typeCap, wchar_t *outId, int idCap);

// Spotify public embed HTML icinden calmalistesi adini ve tum parcalari ayiklar (saf, test edilebilir)
int Innertube_ParseSpotifyEmbedHtml(const char *html, int htmlLen, wchar_t *outPlaylistName, int nameCap,
                                    SpotifyTrackItem *outTracks, int maxTracks);

// Spotify playlist / album / track URL'sinden (spotify.link yonlendirmesi dahil) parcalari ceker
int Innertube_FetchSpotifyPlaylist(const wchar_t *rawUrl, wchar_t *outPlaylistName, int nameCap,
                                   SpotifyTrackItem *outTracks, int maxTracks);

#endif // INNERTUBE_H
