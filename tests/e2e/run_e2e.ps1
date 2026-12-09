param(
    [ValidateSet("1", "2", "3", "4", "all")]
    [string]$Tier = "all",
    [string]$JsonOut = "",
    [switch]$KeepSandbox,
    [string]$Filter = "",
    [int]$Timeout = 120
)

$ErrorActionPreference = "Stop"
$scriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$runner = Join-Path $scriptDir "run_e2e.py"

$pyArgs = @($runner, "--tier", $Tier, "--timeout", "$Timeout")
if ($JsonOut -ne "") {
    $pyArgs += @("--json-out", $JsonOut)
}
if ($KeepSandbox) {
    $pyArgs += "--keep-sandbox"
}
if ($Filter -ne "") {
    $pyArgs += @("--filter", $Filter)
}

& python @pyArgs
exit $LASTEXITCODE
