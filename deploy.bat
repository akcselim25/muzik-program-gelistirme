@echo off
set "CLOUDFLARE_ACCOUNT_ID=ce716fa7a692f5eb5543e4a760631dd4"
echo Cloudflare Pages (aurns.pages.dev) yukleniyor...
call npx wrangler pages deploy deploy_pages --project-name aurns --branch main --commit-dirty=true
if %0% neq 0 goto :fail

echo Cloudflare Workers (aurns.akcselim525.workers.dev) yukleniyor...
call npx wrangler deploy deploy_pages --name aurns --compatibility-date 2026-11-04
if %0% neq 0 goto :fail

echo ===================================================
echo GUNCELLEME BASARIYLA YAYINLANDI!
echo Birincil Adres: https://aurns.pages.dev
echo Yedek Adres:    https://aurns.akcselim525.workers.dev
echo ===================================================
goto :eof

:fail
echo Yukleme sirasinda hata olustu!
exit /b 1
