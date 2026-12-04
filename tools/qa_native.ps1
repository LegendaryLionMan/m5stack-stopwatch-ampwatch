[CmdletBinding()]
param(
    [switch]$UpdateReferences
)

$ErrorActionPreference = "Stop"

function Get-Sha256 {
    param([string]$Path)

    $stream = [System.IO.File]::OpenRead($Path)
    try {
        $sha256 = [System.Security.Cryptography.SHA256]::Create()
        try {
            return [System.BitConverter]::ToString($sha256.ComputeHash($stream))
        }
        finally {
            $sha256.Dispose()
        }
    }
    finally {
        $stream.Dispose()
    }
}

$root = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot ".."))
$exe = [IO.Path]::GetFullPath((Join-Path $root ".pio\build\native\program.exe"))
$referenceDir = Join-Path $root "qa_screenshots"
$scratchRoot = Join-Path ([IO.Path]::GetTempPath()) (
    "m5stack-stopwatch-radiowatch-qa-" + [guid]::NewGuid().ToString("N")
)
$runA = Join-Path $scratchRoot "run-a"
$runB = Join-Path $scratchRoot "run-b"
$expectedNames = @(
    "01_amp_live.png",
    "02_amp_playlist.png",
    "03_amp_buffering.png",
    "04_amp_system_diag.png",
    "05_amp_aod_dim.png",
    "06_amp_offline.png"
)

function Convert-Screenshots([string]$Directory) {
    try {
        Add-Type -AssemblyName System.Drawing -ErrorAction Stop
    }
    catch {
        throw "System.Drawing is required to convert screenshots. Run with Windows PowerShell (powershell.exe): $($_.Exception.Message)"
    }
    $bmps = Get-ChildItem -LiteralPath $Directory -Filter "*.bmp" -File
    if (-not $bmps) {
        throw "No BMP screenshots were generated in $Directory."
    }
    foreach ($file in $bmps) {
        $bitmap = [System.Drawing.Bitmap]::new($file.FullName)
        try {
            $pngPath = [IO.Path]::ChangeExtension($file.FullName, ".png")
            $bitmap.Save($pngPath, [System.Drawing.Imaging.ImageFormat]::Png)
        }
        finally {
            $bitmap.Dispose()
        }
        Remove-Item -LiteralPath $file.FullName
    }
}

try {
    Push-Location $root
    try {
        & pio run -e native
        if ($LASTEXITCODE -ne 0) { throw "Native simulator build failed." }
        & $exe --qa-tests
        if ($LASTEXITCODE -ne 0) { throw "Watch feature tests failed." }

        New-Item -ItemType Directory -Force -Path $runA, $runB | Out-Null
        & $exe --qa-shots $runA
        if ($LASTEXITCODE -ne 0) { throw "First screenshot replay failed." }
        & $exe --qa-shots $runB
        if ($LASTEXITCODE -ne 0) { throw "Second screenshot replay failed." }
    }
    finally {
        Pop-Location
    }

    Convert-Screenshots $runA
    Convert-Screenshots $runB

    $mismatches = 0
    foreach ($name in $expectedNames) {
        $actualA = Join-Path $runA $name
        $actualB = Join-Path $runB $name
        if (-not (Test-Path -LiteralPath $actualA) -or
            -not (Test-Path -LiteralPath $actualB)) {
            Write-Output "FAIL: Missing deterministic screenshot $name."
            $mismatches++
            continue
        }
        if ((Get-Sha256 -Path $actualA) -ne
            (Get-Sha256 -Path $actualB)) {
            Write-Output "FAIL: Replayed screenshot differs: $name."
            $mismatches++
        }
    }

    if ($mismatches -eq 0 -and $UpdateReferences) {
        New-Item -ItemType Directory -Force -Path $referenceDir | Out-Null
        foreach ($name in $expectedNames) {
            Copy-Item -LiteralPath (Join-Path $runA $name) `
                -Destination (Join-Path $referenceDir $name) -Force
        }
        Write-Output "Updated visual references in $referenceDir."
    }
    elseif (-not $UpdateReferences) {
        foreach ($name in $expectedNames) {
            $actual = Join-Path $runA $name
            $reference = Join-Path $referenceDir $name
            if (-not (Test-Path -LiteralPath $reference)) {
                Write-Output "FAIL: Missing visual reference $reference."
                $mismatches++
            }
            elseif ((Get-Sha256 -Path $actual) -ne
                    (Get-Sha256 -Path $reference)) {
                Write-Output "FAIL: Screenshot differs from reference: $name."
                $mismatches++
            }
        }
    }

    if ($mismatches -ne 0) {
        throw "Native visual QA failed with $mismatches issue(s)."
    }
    Write-Output "Feature tests and deterministic screenshot checks passed."
}
finally {
    if (Test-Path -LiteralPath $scratchRoot) {
        Remove-Item -LiteralPath $scratchRoot -Recurse -Force
    }
}
