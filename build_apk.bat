@echo off
set "JAVA_HOME=C:\Users\akcel\.jdks\jbr-21.0.11"
set "PATH=%JAVA_HOME%\bin;%PATH%"
cd /d "%~dp0android"
call "C:\Users\akcel\.gradle\wrapper\dists\gradle-8.7-bin\bhs2wmbdwecv87pi65oeuq5iu\gradle-8.7\bin\gradle.bat" assembleRelease --no-daemon
if %errorlevel% equ 0 (
    echo APK BUILD SUCCESS!
    copy /Y "%~dp0android\app\build\outputs\apk\release\app-release.apk" "%~dp0Aurns.apk"
) else (
    echo APK BUILD FAILED!
)
