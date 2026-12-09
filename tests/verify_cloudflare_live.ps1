$ErrorActionPreference = "Stop"

$targets = @(
    @{ Name = "Pages Home"; Url = "https://aurns.pages.dev/"; MinBytes = 1000; TextCheck = "AURNS" },
    @{ Name = "Pages Version"; Url = "https://aurns.pages.dev/version.txt"; MinBytes = 5; TextCheck = "1." },
    @{ Name = "Workers Version"; Url = "https://aurns.akcselim525.workers.dev/version.txt"; MinBytes = 5; TextCheck = "1." },
    @{ Name = "Pages EXE"; Url = "https://aurns.pages.dev/Aurns.exe"; MinBytes = 100000; Magic = "MZ" },
    @{ Name = "Pages APK"; Url = "https://aurns.pages.dev/Aurns.apk"; MinBytes = 1000000; Magic = "PK" }
)

$allOk = $true
foreach ($t in $targets) {
    $tmp = Join-Path $env:TEMP ("aurns_live_check_" + [guid]::NewGuid().ToString("N") + ".bin")
    try {
        $code = & curl.exe -sSL --max-time 20 -o $tmp -w "%{http_code}" $t.Url
        if ($code -ne "200") {
            Write-Host "[FAIL] $($t.Name): HTTP $code ($($t.Url))" -ForegroundColor Red
            $allOk = $false
            continue
        }
        $len = (Get-Item $tmp).Length
        if ($len -lt $t.MinBytes) {
            Write-Host "[FAIL] $($t.Name): Boyut cok kucuk ($len < $($t.MinBytes))" -ForegroundColor Red
            $allOk = $false
            continue
        }
        if ($t.ContainsKey("Magic")) {
            $bytes = [System.IO.File]::ReadAllBytes($tmp)
            $hdr = [System.Text.Encoding]::ASCII.GetString($bytes, 0, [Math]::Min(2, $bytes.Length))
            if ($hdr -ne $t.Magic) {
                Write-Host "[FAIL] $($t.Name): Beklenen dosya basligi '$($t.Magic)', alinan '$hdr'" -ForegroundColor Red
                $allOk = $false
                continue
            }
        }
        if ($t.ContainsKey("TextCheck")) {
            $txt = Get-Content -Path $tmp -Raw -Encoding UTF8
            if ($txt -notlike "*$($t.TextCheck)*") {
                Write-Host "[FAIL] $($t.Name): Icerikte '$($t.TextCheck)' bulunamadi" -ForegroundColor Red
                $allOk = $false
                continue
            }
        }
        Write-Host "[PASS] $($t.Name): HTTP $code, $len byte" -ForegroundColor Green
    } finally {
        if (Test-Path $tmp) { Remove-Item -Force $tmp }
    }
}

if (-not $allOk) {
    exit 1
}
Write-Host "Tum Cloudflare canli uclari dogrulandi." -ForegroundColor Cyan
