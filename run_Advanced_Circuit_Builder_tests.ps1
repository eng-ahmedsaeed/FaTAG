param(
    [string]$Exe = "compiler.exe"
)

$ErrorActionPreference = "Continue"
$root = Split-Path -Parent $MyInvocation.MyCommand.Path

if (-not [System.IO.Path]::IsPathRooted($Exe)) {
    $Exe = Join-Path $root $Exe
}

if (-not (Test-Path $Exe)) {
    Write-Host "ERROR: executable not found: $Exe" -ForegroundColor Red
    exit 1
}

$testDirs = @(
    @{ Name = "Advanced Valid Circuit Build"; Path = Join-Path $root "tests\Advanced_Valid_Circuit_Build_test"; Valid = $true },
    @{ Name = "Advanced Invalid Circuit Build"; Path = Join-Path $root "tests\Advanced_Invalid_Circuit_Build_test"; Valid = $false }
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
        $expectedError = $null

        if ($file.Name -match "(E\d{2})") {
            $expectedError = $Matches[1]
            if ($expectedError -in @("E01", "E02", "E03", "E10")) {
                $expectedExit = 2
            } else {
                $expectedExit = 3
            }
        }

        $ok = ($actualExit -eq $expectedExit)
        if ($ok -and $expectedError) {
            $ok = $output -match [regex]::Escape($expectedError)
        }

        if ($ok) {
            $passed++
            Write-Host "[PASS] $($file.Name)" -ForegroundColor Green
        } else {
            $failed++
            Write-Host "[FAIL] $($file.Name)" -ForegroundColor Red
            Write-Host "Expected Exit Code: $expectedExit"
            Write-Host "Actual Exit Code:   $actualExit"
            if ($expectedError) { Write-Host "Expected Error:     $expectedError" }
            Write-Host "Program output:"
            Write-Host $output
        }
    }
}

Write-Host "`n========== ADVANCED TEST SUMMARY ==========" -ForegroundColor Cyan
Write-Host "Passed: $passed" -ForegroundColor Green
Write-Host "Failed: $failed" -ForegroundColor Red
Write-Host "Total : $($passed + $failed)"

if ($failed -gt 0) { exit 1 } else { exit 0 }
