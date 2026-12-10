@echo off
set CLOUDFLARE_ACCOUNT_ID=ce716fa7a692f5eb5543e4a760631dd4
echo Cloudflare Pages yukleniyor...
call npx wrangler pages deploy deploy_pages --project-name aurns --branch main --commit-dirty=true
if errorlevel 1 exit /b 1
echo Cloudflare Workers yukleniyor...
call npx wrangler deploy deploy_pages --name aurns --compatibility-date 2026-11-04
if errorlevel 1 exit /b 1
echo GUNCELLEME BASARIYLA YAYINLANDI!
