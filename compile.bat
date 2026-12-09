@echo off
zig rc /fo resource.res resource.rc
zig cc -Oz -Wall -Wextra -ffunction-sections -fdata-sections "-Wl,--gc-sections" -s src/main.c src/d2d_ui.c src/player.c src/playlist.c src/user_playlists.c src/config.c src/search_history.c src/search.c src/dl_speed.c src/innertube.c src/updater.c src/network.c src/friends.c src/jam.c src/stream_proxy.c src/device_sync.c resource.res -o Aurns.exe -luser32 -lgdi32 -ld2d1 -ldwrite -lcomctl32 -lcomdlg32 -lshell32 -lshlwapi -lole32 -loleaut32 -luuid -ldwmapi -lwinhttp -lws2_32 "-Wl,--subsystem,windows"
if %errorlevel% equ 0 (
    del /Q resource.res >nul 2>nul
    echo Derleme basarili! Yalnizca Aurns.exe olusturuldu.
) else (
    echo Derleme sirasinda hata olustu!
)
