
param(
    [string]$ResultsDir = (Join-Path (Split-Path -Parent $PSScriptRoot) "benchmark_results")
)

$ErrorActionPreference = "Stop"
$Tolerance = 0.011

$script:Checks = 0
$script:Failures = 0

function Check {
    param([string]$Name, [bool]$Condition, [string]$Details = "")

    $script:Checks++

    if ($Condition) {
        Write-Host "[PASS] $Name $Details" -ForegroundColor Green
    }
    else {
        $script:Failures++
        Write-Host "[FAIL] $Name $Details" -ForegroundColor Red
    }
}

function Check-Percentage {
    param(
        [string]$Name,
        [double]$Calculated,
        [double]$Reported
    )

    $Difference = [Math]::Abs($Calculated - $Reported)

    Check $Name ($Difference -le $Tolerance) (
        "Calculated=$([Math]::Round($Calculated,4))%, Reported=$Reported%"
    )
}

Write-Host "`n========== FaTA-G CALCULATION VALIDATOR ==========" -ForegroundColor Cyan

if (!(Test-Path $ResultsDir)) {
    Write-Host "Results directory not found: $ResultsDir" -ForegroundColor Red
    exit 1
}

$Reports = @(Get-ChildItem $ResultsDir -Filter "*.report.json" -File)

if ($Reports.Count -eq 0) {
    Write-Host "No JSON reports found." -ForegroundColor Red
    exit 1
}

foreach ($Report in $Reports) {

    Write-Host "`n==========================================" -ForegroundColor Cyan
    Write-Host "Benchmark: $($Report.BaseName)" -ForegroundColor Cyan
    Write-Host "==========================================" -ForegroundColor Cyan

    try {
        $Json = Get-Content $Report.FullName -Raw | ConvertFrom-Json

        # Required JSON sections
        Check "Circuit section exists" ($null -ne $Json.circuit)
        Check "Faults section exists" ($null -ne $Json.faults)
        Check "ATPG section exists" ($null -ne $Json.atpg)
        Check "Coverage section exists" ($null -ne $Json.coverage)

        if ($null -eq $Json.faults -or
            $null -eq $Json.atpg -or
            $null -eq $Json.coverage) {
            throw "Missing required JSON section."
        }

        # Fault counts
        $D = [double]$Json.atpg.detected
        $U = [double]$Json.atpg.undetectable
        $A = [double]$Json.atpg.aborted
        $T = [double]$Json.faults.evaluated

        $SA0 = [double]$Json.faults.sa0
        $SA1 = [double]$Json.faults.sa1

        # Validate integer and non-negative counts
        foreach ($Item in @(
            @{Name="Detected"; Value=$D},
            @{Name="Undetectable"; Value=$U},
            @{Name="Aborted"; Value=$A},
            @{Name="Evaluated"; Value=$T},
            @{Name="SA0"; Value=$SA0},
            @{Name="SA1"; Value=$SA1}
        )) {
            Check "$($Item.Name) is non-negative integer" (
                $Item.Value -ge 0 -and
                $Item.Value -eq [Math]::Floor($Item.Value)
            ) "Value=$($Item.Value)"
        }

        # Fault accounting
        Check "T = D + U + A" (
            $T -eq ($D + $U + $A)
        ) "$T = $D + $U + $A"

        Check "SA0 + SA1 = T" (
            ($SA0 + $SA1) -eq $T
        ) "$SA0 + $SA1 = $T"

        if ($T -le 0 -or ($T - $U) -le 0) {
            throw "Invalid coverage denominator."
        }

        if ($D -gt $T -or $U -gt $T -or $A -gt $T) {
            throw "Fault count exceeds evaluated faults."
        }

        # Independent calculations
        $FC = ($D / $T) * 100
        $TC = ($D / ($T - $U)) * 100
        $AE = (($D + $U) / $T) * 100

        Check-Percentage "Fault Coverage" $FC ([double]$Json.coverage.fc)
        Check-Percentage "Test Coverage" $TC ([double]$Json.coverage.tc)
        Check-Percentage "ATPG Efficiency" $AE ([double]$Json.coverage.ae)

        # SA0 / SA1 detection table validation
        $Table = @($Json.detection_table)

        Check "Detection table count = D" (
            $Table.Count -eq $D
        ) "Table=$($Table.Count), Detected=$D"

        $SA0Detected = @($Table | Where-Object { $_.type -eq "SA0" }).Count
        $SA1Detected = @($Table | Where-Object { $_.type -eq "SA1" }).Count

        Check "SA0 detection count" (
            $SA0Detected -le $SA0
        ) "Detected=$SA0Detected, Total=$SA0"

        Check "SA1 detection count" (
            $SA1Detected -le $SA1
        ) "Detected=$SA1Detected, Total=$SA1"

        if ($SA0 -gt 0) {
            $SA0Coverage = ($SA0Detected / $SA0) * 100
            Check-Percentage "SA0 Coverage" $SA0Coverage ([double]$Json.coverage.sa0)
        }

        if ($SA1 -gt 0) {
            $SA1Coverage = ($SA1Detected / $SA1) * 100
            Check-Percentage "SA1 Coverage" $SA1Coverage ([double]$Json.coverage.sa1)
        }

        # Detection IDs must be unique
        $IDs = @($Table | ForEach-Object { $_.id })
        $UniqueIDs = @($IDs | Select-Object -Unique)

        Check "Detection IDs are unique" (
            $IDs.Count -eq $UniqueIDs.Count
        )

        # Every detection must reference existing vectors
        $Vectors = @($Json.vectors)
        $VectorCount = $Vectors.Count
        $VectorSet = @{}

        foreach ($Vector in $Vectors) {
            $VectorSet[$Vector] = $true
        }

        Check "Vector count = patterns_after" (
            $VectorCount -eq [int]$Json.atpg.patterns_after
        ) "Vectors=$VectorCount, Reported=$($Json.atpg.patterns_after)"

        $AllReferencesValid = $true

        foreach ($Fault in $Table) {
            if ($null -eq $Fault.vectors -or $Fault.vectors.Count -eq 0) {
                $AllReferencesValid = $false
                continue
            }

            foreach ($Reference in $Fault.vectors) {
                if (!$VectorSet.ContainsKey($Reference)) {
                    $AllReferencesValid = $false
                }
            }
        }

        Check "Detection table vector references are valid" $AllReferencesValid

        # Vector format: binary inputs, correct input width
        $InputWidth = [int]$Json.circuit.primary_inputs
        $VectorsValid = $true

        foreach ($Vector in $Vectors) {
            if ($Vector -notmatch '^[01]+$' -or $Vector.Length -ne $InputWidth) {
                $VectorsValid = $false
            }
        }

        Check "All vectors have valid binary format and width" $VectorsValid

        # Validate reported percentages are within range
        foreach ($Metric in @(
            @{Name="FC"; Value=[double]$Json.coverage.fc},
            @{Name="TC"; Value=[double]$Json.coverage.tc},
            @{Name="AE"; Value=[double]$Json.coverage.ae}
        )) {
            Check "$($Metric.Name) is between 0 and 100" (
                $Metric.Value -ge 0 -and $Metric.Value -le 100
            )
        }
    }
    catch {
        Check "Report validation completed" $false $_.Exception.Message
    }
}

Write-Host "`n========== FINAL SUMMARY ==========" -ForegroundColor Cyan
Write-Host "Reports: $($Reports.Count)"
Write-Host "Checks: $script:Checks"
Write-Host "Failures: $script:Failures"

if ($script:Failures -eq 0) {
    Write-Host "`nALL CALCULATION CHECKS PASSED" -ForegroundColor Green
    exit 0
}
else {
    Write-Host "`nVALIDATION FAILED" -ForegroundColor Red
    exit 1
}
