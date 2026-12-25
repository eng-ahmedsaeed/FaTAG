# Stage 7 integration tests for FaTA-G (run from the project root).
# Purpose: build the tool, run c17 through every main option, check exit codes.
# Input:   benchmarks\c17.bench     Output: PASS/FAIL lines and files in out\
Set-Location $PSScriptRoot
$script:failed = 0

function Check($name, $ok) {
    if ($ok) { Write-Host "PASS  $name" -ForegroundColor Green }
    else { Write-Host "FAIL  $name" -ForegroundColor Red; $script:failed++ }
}

function Run($bench, $tag, $extra) {
    $script:report = "out\$tag.report.txt"
    $all = @($bench, "--out", $script:report, "--json", "out\$tag.report.json") + $extra
    $script:message = (& .\fata-g.exe @all 2>&1 | Out-String)
    $script:code = $LASTEXITCODE
}

function Has($line) {
    return [bool](Select-String -Path $script:report -SimpleMatch $line -Quiet)
}

# ---- build ----
$sources = (Get-ChildItem src -Recurse -Filter *.cpp | Where-Object Name -ne 'atpg.cpp').FullName
g++ -std=c++17 -O2 -Iinclude main.cpp $sources -o fata-g.exe
if ($LASTEXITCODE -ne 0) { Write-Host "Build failed"; exit 1 }
New-Item -ItemType Directory -Force out | Out-Null
Remove-Item out\* -Force -ErrorAction SilentlyContinue

$c17 = "benchmarks\c17.bench"

# ---- normal runs ----
$time = Measure-Command { Run $c17 "default" @() }
Check "default run exits 0" ($code -eq 0)
Check "17 lines" (Has "Lines : 17")
Check "22 collapsed faults" (Has "Collapsed faults : 22")
Check "100% fault coverage" (Has "Fault coverage (FC) : 100.00%")
$json = Get-Content out\default.report.json -Raw | ConvertFrom-Json
$keys = "circuit", "faults", "atpg", "coverage", "detection_table", "vectors"
Check "JSON has all top-level keys" (@($keys | Where-Object { $json.PSObject.Properties.Name -notcontains $_ }).Count -eq 0)
Write-Host ("      wall time: {0:N2} s" -f $time.TotalSeconds)

Run $c17 "again" @()
$a = Get-Content out\default.report.txt | Where-Object { $_ -notmatch '^(Date|CPU time)' }
$b = Get-Content out\again.report.txt | Where-Object { $_ -notmatch '^(Date|CPU time)' }
Check "same seed gives the same report" (($a -join "`n") -eq ($b -join "`n"))

Run $c17 "none" @("--collapse", "none")
Check "--collapse none keeps 34 faults" (($code -eq 0) -and (Has "Faults detected : 34"))

Run $c17 "zero" @("--fill", "zero")
Check "--fill zero detects 22" (($code -eq 0) -and (Has "Faults detected : 22"))

Run $c17 "nodrop" @("--no-drop", "--seed", "5")
Check "--no-drop with --seed 5 detects 22" (($code -eq 0) -and (Has "Faults detected : 22"))

"11110", "00100", "00111", "11000", "01101", "10011" | Set-Content -Encoding ascii out\c17.vec
Run $c17 "faultsim" @("--mode", "faultsim", "--vectors", "out\c17.vec")
Check "faultsim mode detects 22" (($code -eq 0) -and (Has "Faults detected : 22"))

# ---- error exit codes (no report may be written) ----
"INPUT(a)", "OUTPUT(y)", "y = FOO(a, a)" | Set-Content -Encoding ascii out\syntax.bench
"INPUT(a)", "OUTPUT(y)", "y = AND(a, b)" | Set-Content -Encoding ascii out\semantic.bench

Run "missing.bench" "e1" @()
Check "missing file exits 1" (($code -eq 1) -and -not (Test-Path $report))
Run "out\syntax.bench" "e2" @()
Check "unknown gate exits 2 (E01 line 3)" (($code -eq 2) -and ($message -match "ERROR E01 line 3") -and -not (Test-Path $report))
Run "out\semantic.bench" "e3" @()
Check "undriven net exits 3 (E05 line 3)" (($code -eq 3) -and ($message -match "ERROR E05 line 3") -and -not (Test-Path $report))

Write-Host "`nFailed checks: $script:failed"
exit $script:failed