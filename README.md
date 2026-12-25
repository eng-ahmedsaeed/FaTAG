# FaTA-G: Fault Analysis and Test Pattern Generation Tool

FaTA-G reads a combinational gate-level netlist in ISCAS `.bench` format, models single stuck-at faults, simulates them, generates test patterns using PODEM, identifies undetectable faults, and reports fault coverage.

## Requirements

- A C++17 compiler (g++ / MinGW-w64).
- CMake 3.14 or newer (only required for the CMake build).

## Build

### Windows (PowerShell)

Run from the project root:

```powershell
g++ -std=c++17 -O2 -Iinclude main.cpp (Get-ChildItem src -Recurse -Filter *.cpp).FullName -o fata-g.exe
```

### Linux / macOS

```bash
g++ -std=c++17 -O2 -Iinclude main.cpp $(find src -name "*.cpp") -o fata-g
```

### Using CMake

```bash
cmake -S . -B build
cmake --build build
```

## Usage

```text
fata-g <netlist.bench> [options]
```

### Command-Line Options

| Option | Default | Description |
|---|---|---|
| `--mode atpg\|faultsim` | `atpg` | Generate test patterns or only simulate supplied vectors. |
| `--vectors <file>` | None | Input vectors (required for `faultsim`; optional seed patterns in `atpg`). |
| `--out <file>` | `<netlist>.report.txt` | Output text report. |
| `--json <file>` | `<netlist>.report.json` | Output JSON report. |
| `--collapse equiv\|none` | `equiv` | Enable or disable structural equivalence fault collapsing. |
| `--fill random\|zero` | `random` | Determines how don't-care (`X`) inputs are filled. |
| `--seed <n>` | `1` | Random number generator seed. |
| `--backtrack-limit <n>` | `1000` | PODEM backtracking limit per fault. |
| `--time-limit <sec>` | `60` | Time budget for the run. |
| `--no-drop` | Off | Disable fault dropping in the final simulation. |

The default report filenames use the netlist path without the `.bench` extension.

## Examples

### Windows (PowerShell)

Generate test patterns for the `c17` circuit:

```powershell
.\fata-g.exe benchmarks\c17.bench
```

Evaluate all faults without collapsing and use zero filling:

```powershell
.\fata-g.exe benchmarks\c17.bench --collapse none --fill zero
```

Simulate user-provided test vectors:

```powershell
.\fata-g.exe benchmarks\c17.bench --mode faultsim --vectors my_vectors.txt
```

## Vector File Format

The vector file contains one pattern per line. Each character (`0`, `1`, `x`, or `X`) represents one primary input, following the declared `INPUT` order.

- Whitespace is ignored.
- `#` starts a comment.
- The vector length must match the number of primary inputs.

Example:

```text
# G1 G2 G3 G6 G7
11110
001x0
```

## Exit Codes

| Code | Meaning |
|---|---|
| `0` | Successful execution, including runs with aborted faults. |
| `1` | Usage or I/O error. |
| `2` | Netlist syntax error (E01, E02, E03, E10). |
| `3` | Netlist semantic error (E04–E09). |

On an error, the program writes one error line to `stderr` and does not produce a report.

## Reports

FaTA-G generates two reports:

- **Text report (`.report.txt`):** Contains circuit statistics, fault information, test generation results, coverage analysis, a detection table, and generated test vectors.
- **JSON report (`.report.json`):** Provides structured results under the following top-level keys:
  - `circuit`
  - `faults`
  - `atpg`
  - `coverage`
  - `detection_table`
  - `vectors`

### Coverage Metrics

Let:

- **D** = Number of detected faults.
- **U** = Number of proven undetectable faults.
- **A** = Number of aborted faults.
- **T** = Total evaluated faults (`T = D + U + A`).

The reported metrics are:

| Metric | Formula | Description |
|---|---|---|
| Fault Coverage (FC) | `D / T × 100` | Percentage of all evaluated faults detected. |
| Test Coverage (TC) | `D / (T - U) × 100` | Percentage of detectable or unresolved faults detected. |
| ATPG Effectiveness (AE) | `(D + U) / T × 100` | Percentage of faults whose status was resolved. |

In `faultsim` mode, faults not detected by the supplied vectors are counted as aborted because the mode does not attempt to prove them undetectable.

## Algorithms

1. **Parsing:** A scanner produces tokens, and a recursive-descent parser builds the circuit. Errors carry an error code and, where applicable, a line number.

2. **Levelization:** Kahn's topological sorting algorithm determines the evaluation order and gate levels while detecting combinational loops.

3. **Line and Fault Generation:** Every net has a stem. Nets with multiple destinations also have branches. Each line is assigned SA0 and SA1 faults.

4. **Fault Collapsing:** Structural equivalence classes are merged using a union-find data structure, retaining an input-side representative.

5. **Fault Simulation:** The tool implements parallel-pattern and parallel-fault simulation, processing up to 64 patterns or faults per batch, respectively. Serial and deductive fault simulation are also supported.

6. **Random Pattern Generation:** Random input patterns are generated in batches of 64. Pattern generation stops when a batch detects no additional faults, or when the configured run time is reached.

7. **PODEM:** Remaining faults are targeted using five-valued logic (`0`, `1`, `X`, `D`, `D'`), objective selection, backtrace, and backtracking. Branches where the fault cannot be activated or propagated are pruned. A fault is classified as undetectable only when the search is exhausted; otherwise, reaching a configured limit results in an aborted status.

8. **X-Filling and Pattern Compaction:** Don't-care inputs are filled with zero or random values. Reverse-order fault simulation then removes redundant patterns.

## Project Structure

```text
FaTA-G/
├── main.cpp              # Command-line interface and program orchestration
├── include/              # Header files
├── src/
│   ├── parser/           # Scanner and parser
│   ├── circuit/          # Circuit representation and levelization
│   ├── simulation/       # Logic and fault simulation
│   ├── fault/            # Lines, faults, collapsing, injection, and results
│   ├── atpg/             # Five-valued logic, PODEM, validation, and ATPG flow
│   ├── patterns/         # X-filling and pattern compaction
│   └── reporting/        # Coverage analysis and report generation
├── benchmarks/           # Benchmark netlists
└── tests/                # Module and integration tests
```



## Testing

Run the integration test script from the project root using PowerShell:

```powershell
powershell -ExecutionPolicy Bypass -File .\run_integration_tests.ps1
```

The integration tests build the tool and verify the `c17` benchmark results, command-line options, and expected exit codes.

The project also includes module-level tests under the `tests/` directory.

## Benchmarking and Independent Validation

In addition to the integration tests, FaTA-G provides scripts to run the ISCAS'85 benchmark suite and independently validate the generated fault-detection results.

### Prerequisites

- Windows with PowerShell.
- A C++17-compatible compiler (`g++`) available in `PATH`.
- Python 3 installed and available in `PATH`.
- The ISCAS'85 benchmark files available under `benchmarks/ISCAS85/`.

Run all commands from the project root.

### 1. Run the ISCAS'85 Benchmarks

Execute:

```powershell
.\run_all_benchmarks.ps1
```

The script automatically:

1. Finds the `.bench` files under `benchmarks/ISCAS85/`.
2. Compiles FaTA-G using `g++` and C++17.
3. Runs ATPG on each benchmark with a 120-second time limit.
4. Generates text and JSON reports.
5. Records execution logs and benchmark summaries.

**Output location:**

```text
benchmark_results/
└── FATAG_reports/
    ├── benchmark_summary.csv
    ├── [benchmark-specific reports]
    └── [execution logs]
```

### 2. Run the Independent Python Validation

After completing the benchmark runs, execute:

```powershell
.\run_Py_Sim.ps1
```

This script runs the independent Python fault simulator:

```text
tests/Independent_python_sim/independent_bench_fault_simulator.py
```

The independent simulator evaluates the benchmark circuits and compares its fault-detection results against the FaTA-G reports.

**Validation output location:**

```text
benchmark_results/
└── FATAG_reports/
    └── Python simulator report/
        └── [generated validation results]
```

### 3. Review the Results

After both scripts finish:

- Check `benchmark_summary.csv` for the benchmark execution summary.
- Inspect the generated FaTA-G text and JSON reports.
- Review the Python simulator reports for independent validation results.
- Check the execution logs for any failed runs or errors.

**Important:** The independent validation checks the agreement between the reported fault detections and the independent simulator. It does not, by itself, prove PODEM completeness, correctness of all fault-collapsing classes, or 100% fault coverage.

## Project Status

The tool has been verified using the `c17` benchmark and evaluated on larger ISCAS'85 benchmark circuits.

- `c17`: 17 lines, 34 uncollapsed faults, and 22 faults after equivalence collapsing.
- The `c17` benchmark achieved 100% fault coverage.
- Larger benchmark evaluation covered nine ISCAS'85 circuits: `c17`, `c432`, `c880`, `c1908`, `c2670`, `c3540`, `c5315`, `c6288`, and `c7552`.
- Automated benchmark execution and report generation were validated for all nine circuits.
- Independent fault-simulation validation was performed against the generated detection results.

See the project report for detailed benchmark results and validation methodology.

## Limitations

- Sequential circuits (`DFF`) are not supported.
- `vdd` and `gnd` constants are not supported.
