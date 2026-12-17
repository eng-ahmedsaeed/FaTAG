$ErrorActionPreference = "Continue"

# Project root
$projectRoot = "D:\FATAG"

# Automatically locate test files
$testCpp = Get-ChildItem $projectRoot -Recurse -Filter "circuit_structure_test.cpp" |
           Select-Object -First 1

$benchFile = Get-ChildItem $projectRoot -Recurse -Filter "V20_structure_topology.bench" |
             Select-Object -First 1

if ($null -eq $testCpp) {
    Write-Host "ERROR: circuit_structure_test.cpp not found!" -ForegroundColor Red
    exit 1
}

if ($null -eq $benchFile) {
    Write-Host "ERROR: V20_structure_topology.bench not found!" -ForegroundColor Red
    exit 1
}

# Source files
$sourceFiles = @(
    "$projectRoot\src\parser\Parser.cpp",
    "$projectRoot\src\parser\Scanner.cpp",
    "$projectRoot\src\circuit\circuit.cpp"
)

foreach ($source in $sourceFiles) {
    if (-not (Test-Path $source)) {
        Write-Host "Missing source file: $source" -ForegroundColor Red
        exit 1
    }
}

# Compile test executable
$exe = "$projectRoot\circuit_structure_test.exe"

g++ -std=c++17 -I "$projectRoot\include" -I "$projectRoot\src" `
    $testCpp.FullName $sourceFiles -o $exe

if ($LASTEXITCODE -ne 0) {
    Write-Host "Structure test compilation failed." -ForegroundColor Red
    exit 1
}

# Run test
& $exe $benchFile.FullName

exit $LASTEXITCODE