param(
    [string]$Exe = "compiler.exe"
)

$ErrorActionPreference = "Continue"

# Project root = folder containing this script
$root = Split-Path -Parent $MyInvocation.MyCommand.Path

# Resolve compiler.exe relative to project root
if (-not [System.IO.Path]::IsPathRooted($Exe)) {
    $Exe = Join-Path $root $Exe
}

if (-not (Test-Path $Exe)) {
    Write-Host "ERROR: compiler.exe not found!" -ForegroundColor Red
    exit 1
}

# Your actual test folders
$testDirs = @(
    @{
        Name = "Valid Circuit Build"
        Path = Join-Path $root "tests\Valid_Circuit_Build_test"
        Valid = $true
    },
    @{
        Name = "Invalid Circuit Build"
        Path = Join-Path $root "tests\Invalid_Circuit_Build_test"
        Valid = $false
    }
)

$passed = 0
$failed = 0

foreach ($group in $testDirs) {

    Write-Host "`n========== $($group.Name) ==========" -ForegroundColor Cyan

    if (-not (Test-Path $group.Path)) {
        Write-Host "Folder not found: $($group.Path)" -ForegroundColor Red
        $failed++
        continue
    }

    $files = Get-ChildItem -Path $group.Path -Filter "*.bench" -File | Sort-Object Name

    foreach ($file in $files) {

     $output = (& $Exe $file.FullName 2>&1 | ForEach-Object { "$_" }) -join "`n"
$actualExit = $LASTEXITCODE

        $expectedExit = if ($group.Valid) { 0 } else { 3 }

        # E03 is currently mapped to exit code 2 in Common.h
        if ($file.Name -match "E03") {
            $expectedExit = 2
        }

        $ok = ($actualExit -eq $expectedExit)

        # If filename contains an error code, verify it too
        if ($ok -and $file.Name -match "(E\d{2})") {
            $expectedError = $Matches[1]
            $ok = $output -match [regex]::Escape($expectedError)
        }

        if ($ok) {
            $passed++
            Write-Host "[PASS] $($file.Name)" -ForegroundColor Green
        }
        else {
            $failed++
            Write-Host "[FAIL] $($file.Name)" -ForegroundColor Red
            Write-Host "Expected Exit Code: $expectedExit"
            Write-Host "Actual Exit Code: $actualExit"
            Write-Host "Output:"
            Write-Host $output
        }
    }
}

Write-Host "`n========== TEST SUMMARY ==========" -ForegroundColor Cyan
Write-Host "Passed: $passed" -ForegroundColor Green
Write-Host "Failed: $failed" -ForegroundColor Red
Write-Host "Total : $($passed + $failed)"

if ($failed -gt 0) {
    exit 1
}
else {
    exit 0
}