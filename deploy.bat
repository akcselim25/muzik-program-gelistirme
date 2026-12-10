@echo off
set "CLOUDFLARE_API_TOKEN=cfat_InUu6eflgugXQUlDCjzSp8OWa1jyC5OdFtX04mXu4621bfcb"
set "CLOUDFLARE_ACCOUNT_ID=ce716fa7a692f5eb5543e4a760631dd4"
echo Cloudflare sunucusuna guncelleme paketi yukleniyor...
call npx wrangler deploy deploy_pages --name aurns --compatibility-date 2026-11-04
if %errorlevel% equ 0 (
    echo.
    echo ===================================================
    echo GUNCELLEME BASARIYLA YAYINLANDI!
    echo Canli Adres: https://aurns.akcselim525.workers.dev
    echo ===================================================
) else (
    echo.
    echo Yukleme sirasinda hata olustu!
)
