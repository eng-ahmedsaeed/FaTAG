# ================= CONFIGURATION =================

$validPath = ".\tests\ValidParser_scanner_test"
$invalidPath = ".\tests\InvalidParser_Scanner_test"

$passed = 0
$failed = 0
$results = @()

# ================= CHECK EXECUTABLE =================

if (-not (Test-Path ".\compiler.exe")) {
    Write-Host "ERROR: compiler.exe not found!" -ForegroundColor Red
    exit 1
}

# ================= VALID TESTS =================

Write-Host "`n========== VALID TESTS ==========" -ForegroundColor Cyan

$validTests = Get-ChildItem $validPath -Filter "*.bench" |
    Where-Object { $_.Name -ne "test.bench" } |
    Sort-Object Name

foreach ($test in $validTests) {

    Write-Host "`n----- $($test.Name) -----" -ForegroundColor Yellow

    $output = & .\compiler.exe $test.FullName 2>&1
    $exitCode = $LASTEXITCODE

    if ($exitCode -eq 0) {
        Write-Host "PASS: Valid input accepted" -ForegroundColor Green
        $passed++
        $status = "PASS"
    }
    else {
        Write-Host "FAIL: Valid input rejected" -ForegroundColor Red
        $output | ForEach-Object { Write-Host $_ }
        $failed++
        $status = "FAIL"
    }

    $results += [PSCustomObject]@{
        Test   = $test.Name
        Type   = "VALID"
        Status = $status
    }
}

# ================= INVALID TESTS =================

Write-Host "`n========== INVALID TESTS ==========" -ForegroundColor Cyan

$invalidTests = Get-ChildItem $invalidPath -Filter "*.bench" |
    Sort-Object Name

foreach ($test in $invalidTests) {

    Write-Host "`n----- $($test.Name) -----" -ForegroundColor Yellow

    $output = & .\compiler.exe $test.FullName 2>&1
    $exitCode = $LASTEXITCODE

    if ($exitCode -ne 0) {
        Write-Host "PASS: Invalid input correctly rejected" -ForegroundColor Green
        $passed++
        $status = "PASS"
    }
    else {
        Write-Host "FAIL: Invalid input incorrectly accepted" -ForegroundColor Red
        $failed++
        $status = "FAIL"
    }

    $results += [PSCustomObject]@{
        Test   = $test.Name
        Type   = "INVALID"
        Status = $status
    }
}

# ================= FINAL SUMMARY =================

$total = $passed + $failed

Write-Host "`n========== TEST RESULTS ==========" -ForegroundColor Cyan

$results | Format-Table -AutoSize

Write-Host "Total Tests : $total"
Write-Host "Passed      : $passed" -ForegroundColor Green
Write-Host "Failed      : $failed" -ForegroundColor Red

if ($failed -eq 0 -and $total -eq 22) {
    Write-Host "`nALL 22 TESTS PASSED!" -ForegroundColor Green
}
else {
    Write-Host "`nSOME TESTS NEED REVIEW!" -ForegroundColor Red
}

# ================= SAVE REPORT =================

$results | Format-Table -AutoSize |
    Out-String |
    Set-Content ".\test_report.txt"

Write-Host "`nReport saved to test_report.txt" -ForegroundColor Cyan