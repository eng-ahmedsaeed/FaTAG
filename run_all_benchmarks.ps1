
$ErrorActionPreference = "Stop"

# ==========================================
# FaTA-G: Build and Run All ISCAS85 Benchmarks
# ==========================================

$Root = Split-Path -Parent $PSScriptRoot
Set-Location $Root

$BenchmarkDir = Join-Path $Root "benchmarks\ISCAS85"
$ResultsDir   = Join-Path $Root "benchmark_results"
$Exe          = Join-Path $Root "fata-g.exe"
$TimeLimit    = 120

New-Item -ItemType Directory -Force -Path $ResultsDir | Out-Null

# ------------------------------------------
# 1. Check benchmark directory
# ------------------------------------------

if (!(Test-Path $BenchmarkDir)) {
    Write-Host "ERROR: Benchmark directory not found: $BenchmarkDir" -ForegroundColor Red
    exit 1
}

$Benchmarks = @(Get-ChildItem -LiteralPath $BenchmarkDir -Filter "*.bench" -File | Sort-Object Name)

if ($Benchmarks.Count -eq 0) {
    Write-Host "ERROR: No .bench files found." -ForegroundColor Red
    exit 1
}

Write-Host "`nFound $($Benchmarks.Count) benchmark files." -ForegroundColor Cyan

# ------------------------------------------
# 2. Build project
# ------------------------------------------

Write-Host "`n========== BUILD ==========" -ForegroundColor Cyan

$SourceFiles = @(
    Get-ChildItem -Path (Join-Path $Root "src") -Recurse -Filter "*.cpp" -File |
    ForEach-Object { $_.FullName }
)

$BuildArgs = @(
    "-std=c++17",
    "-O2",
    "-Iinclude",
    "main.cpp"
) + $SourceFiles + @("-o", $Exe)

& g++ @BuildArgs

if ($LASTEXITCODE -ne 0) {
    Write-Host "BUILD FAILED. Benchmarks were not started." -ForegroundColor Red
    exit 1
}

if (!(Test-Path $Exe)) {
    Write-Host "ERROR: fata-g.exe was not generated." -ForegroundColor Red
    exit 1
}

Write-Host "Build successful." -ForegroundColor Green

# ------------------------------------------
# 3. Run each benchmark
# ------------------------------------------

$Results = @()

foreach ($Bench in $Benchmarks) {

    $Name = [System.IO.Path]::GetFileNameWithoutExtension($Bench.Name)

    $TxtReport = Join-Path $ResultsDir "$Name.report.txt"
    $JsonReport = Join-Path $ResultsDir "$Name.report.json"
    $LogFile = Join-Path $ResultsDir "$Name.run.log"

    Write-Host "`n==========================================" -ForegroundColor Cyan
    Write-Host "Running ATPG: $($Bench.Name)" -ForegroundColor Cyan
    Write-Host "==========================================" -ForegroundColor Cyan

    # Remove previous reports to avoid accepting stale output
    Remove-Item $TxtReport, $JsonReport, $LogFile -Force -ErrorAction SilentlyContinue

    & $Exe $Bench.FullName `
        --mode atpg `
        --time-limit $TimeLimit `
        --out $TxtReport `
        --json $JsonReport *> $LogFile

    $ExitCode = $LASTEXITCODE

    $TxtExists = (Test-Path $TxtReport) -and ((Get-Item $TxtReport).Length -gt 0)
    $JsonExists = (Test-Path $JsonReport) -and ((Get-Item $JsonReport).Length -gt 0)

    $JsonValid = $false

    if ($JsonExists) {
        try {
            $JsonContent = Get-Content $JsonReport -Raw | ConvertFrom-Json
            $JsonValid = ($null -ne $JsonContent)
        }
        catch {
            $JsonValid = $false
        }
    }

    $Status = "PASS"

    if ($ExitCode -ne 0) {
        $Status = "FAIL: Exit code $ExitCode"
    }
    elseif (!$TxtExists) {
        $Status = "FAIL: Missing or empty TXT report"
    }
    elseif (!$JsonExists) {
        $Status = "FAIL: Missing or empty JSON report"
    }
    elseif (!$JsonValid) {
        $Status = "FAIL: Invalid JSON"
    }

    $Result = [PSCustomObject]@{
        Benchmark = $Bench.Name
        ExitCode  = $ExitCode
        TxtReport = $TxtExists
        JsonReport = $JsonExists
        JsonValid = $JsonValid
        Status = $Status
    }

    $Results += $Result

    if ($Status -eq "PASS") {
        Write-Host "PASS: $Name" -ForegroundColor Green
    }
    else {
        Write-Host $Status -ForegroundColor Red
        Write-Host "Check log: $LogFile" -ForegroundColor Yellow
    }
}

# ------------------------------------------
# 4. Save summary
# ------------------------------------------

$SummaryFile = Join-Path $ResultsDir "benchmark_summary.csv"

$Results | Export-Csv -Path $SummaryFile -NoTypeInformation

Write-Host "`n========== FINAL SUMMARY ==========" -ForegroundColor Cyan

$Results | Format-Table -AutoSize

$Passed = @($Results | Where-Object { $_.Status -eq "PASS" }).Count
$Failed = $Results.Count - $Passed

Write-Host "Total benchmarks: $($Results.Count)"
Write-Host "Passed basic checks: $Passed" -ForegroundColor Green
Write-Host "Failed: $Failed" -ForegroundColor Red

Write-Host "`nResults saved in:"
Write-Host $ResultsDir

if ($Failed -gt 0) {
    exit 1
}

exit 0
