#ifndef DEVICE_SYNC_H
#define DEVICE_SYNC_H

#include <windows.h>
#include "playlist.h"

#define DEVICE_SYNC_MAX_OUT   14
#define DEVICE_SYNC_MAX_SEEN  256

// Başlatma / durum yönetimi (kalıcı eşleştirme + çevrimdışı kuyruk)
void DeviceSync_Init(const wchar_t *syncCode, int autoDownload, LONGLONG pairedAtSec);
BOOL DeviceSync_NormalizeCode(const wchar_t *rawInput, wchar_t *outCode, int outCap);
void DeviceSync_GenerateCode(wchar_t *outCode, int outCap);

BOOL DeviceSync_Pair(const wchar_t *code, int autoDownload, LONGLONG pairedAtSec);
void DeviceSync_Unpair(void);
void DeviceSync_SetAutoDownload(int enabled);
int  DeviceSync_EnableInitialLibrarySync(void);

BOOL DeviceSync_IsPaired(void);
BOOL DeviceSync_IsAutoDownloadEnabled(void);
BOOL DeviceSync_IsInitialSyncEnabled(void);
void DeviceSync_GetCode(wchar_t *outCode, int outCap);
void DeviceSync_GetPartnerLabel(wchar_t *outLabel, int outCap);
LONGLONG DeviceSync_NowUnixSec(void);

// MQTT ağ olaylarına bağlanan kancalar
void DeviceSync_OnNetworkConnected(void);
void DeviceSync_NotifyLocalDownload(const wchar_t *ytId, const wchar_t *title);

// Gelen MQTT mesajını işler; bu cihaza otomatik indirilecek eksik parçaları outMissing dizisine doldurur.
// Dönüş: indirilecek parça sayısı (>=0). Sync mesajı değilse 0 döner.
int DeviceSync_HandleNetworkMessage(
    const char *topic,
    const char *payload,
    MissingPlaylistTrack *outMissing,
    int maxMissing,
    BOOL *outStateChanged
);

// Otomatik indirme sonradan açıldığında önbellekteki eşli cihaz listesini yeniden değerlendirir
int DeviceSync_CollectPendingFromLastPeer(MissingPlaylistTrack *outMissing, int maxMissing);

// Birim testler için salt ayrıştırma yardımcısı
int DeviceSync_BuildPayloadForTest(
    const char *devId,
    const char *platform,
    const char *nameUtf8,
    const MissingPlaylistTrack *items,
    const LONGLONG *timestamps,
    int count,
    char *outPayload,
    int outCap
);

#endif // DEVICE_SYNC_H
