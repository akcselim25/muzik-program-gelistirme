@echo off
setlocal enabledelayedexpansion

echo === [1/2] Windows C99 Birim Testleri Derleniyor ve Calistiriliyor ===
set "C_TEST_DIR=%TEMP%\aurns_c_test_bin"
if not exist "%C_TEST_DIR%" mkdir "%C_TEST_DIR%"
set "C_TEST_EXE=%C_TEST_DIR%\c_tests.exe"

zig cc -O2 -Wall -Wextra -Isrc -DUNICODE -D_UNICODE ^
    tests\c_unit_tests.c ^
    src\playlist.c ^
    src\user_playlists.c ^
    src\config.c ^
    src\search_history.c ^
    src\network.c ^
    src\friends.c ^
    src\jam.c ^
    src\updater.c ^
    src\dl_speed.c ^
    src\innertube.c ^
    src\search.c ^
    src\stream_proxy.c ^
    src\device_sync.c ^
    -o "%C_TEST_EXE%" ^
    -luser32 -lshell32 -lshlwapi -lole32 -lwinhttp -lws2_32
if errorlevel 1 (
    echo [HATA] C birim testleri derlenemedi!
    exit /b 1
)

"%C_TEST_EXE%"
set C_EXIT=%errorlevel%
if exist "%C_TEST_DIR%" rmdir /s /q "%C_TEST_DIR%"
if not "%C_EXIT%"=="0" (
    echo [HATA] C birim testleri basarisiz!
    exit /b 1
)

echo.
echo === [2/2] Android Kotlin/JUnit Birim Testleri Calistiriliyor ===
set "JAVA_HOME=C:\Users\akcel\.jdks\jbr-21.0.11"
set "GRAD_DRIVE="
for %%D in (Z Y X W V U T S) do (
    if not exist "%%D:\" (
        subst %%D: . >nul 2>&1
        if not errorlevel 1 (
            set "GRAD_DRIVE=%%D:"
            goto :drive_ready
        )
    )
)
:drive_ready
if defined GRAD_DRIVE (
    pushd "!GRAD_DRIVE!\android"
) else (
    pushd android
)
call C:\Users\akcel\.gradle\wrapper\dists\gradle-8.7-bin\bhs2wmbdwecv87pi65oeuq5iu\gradle-8.7\bin\gradle.bat testDebugUnitTest --no-daemon
set GRADLE_EXIT=%errorlevel%
popd
if defined GRAD_DRIVE (
    subst !GRAD_DRIVE! /d >nul 2>&1
)
if not "%GRADLE_EXIT%"=="0" (
    echo [HATA] Android birim testleri basarisiz!
    exit /b 1
)

echo.
echo TUM TESTLER BASARIYLA TAMAMLANDI!
exit /b 0
