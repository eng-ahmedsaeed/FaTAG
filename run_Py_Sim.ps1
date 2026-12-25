$benchDir = ".\benchmarks\ISCAS85"
$reportDir = ".\benchmark_results\FATAG_reports"
$script = ".\tests\Independent_python_sim\independent_bench_fault_simulator.py"

$passed = 0
$failed = 0
$skipped = 0

Get-ChildItem $benchDir -Filter "*.bench" | ForEach-Object {
    $name = $_.BaseName
    $report = Join-Path $reportDir "$name.report.json"

    Write-Host "`n========================================"
    Write-Host "Running benchmark: $name"
    Write-Host "========================================"

    if (Test-Path $report) {
        python $script $_.FullName $report

        if ($LASTEXITCODE -eq 0) {
            $passed++
        }
        else {
            $failed++
            Write-Host "FAILED: $name" -ForegroundColor Red
        }
    }
    else {
        $skipped++
        Write-Host "SKIPPED: Missing report for $name" -ForegroundColor Yellow
    }
}

Write-Host "`n========== BATCH SUMMARY =========="
Write-Host "Passed:  $passed" -ForegroundColor Green
Write-Host "Failed:  $failed" -ForegroundColor Red
Write-Host "Skipped: $skipped" -ForegroundColor Yellow