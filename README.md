FaTA-G: Fault Analysis and Test Pattern Generation Tool

FaTA-G reads a combinational gate-level netlist in ISCAS .bench format, models single stuck-at faults, simulates them, generates test patterns with PODEM, identifies undetectable faults and reports fault coverage.

Requirements
A C++17 compiler (g++ / MinGW-w64)
CMake 3.14 or newer (only for the CMake build)
Build

Windows PowerShell, from the project root:

powershell
g++ -std=c++17 -O2 -Iinclude main.cpp (Get-ChildItem src -Recurse -Filter *.cpp).FullName -o fata-g.exe

Linux or macOS:

bash
g++ -std=c++17 -O2 -Iinclude main.cpp src/*/*.cpp -o fata-g

With CMake:

bash
cmake -S . -B build
cmake --build build
Usage
fata-g <netlist.bench> [options]
Option	Default	Meaning
--mode atpg|faultsim	atpg	Generate patterns, or only simulate given vectors
--vectors <file>	none	Input vectors (required for faultsim; seed patterns in atpg)
--out <file>	<netlist>.report.txt	Text report
--json <file>	<netlist>.report.json	JSON report
--collapse equiv|none	equiv	Structural equivalence collapsing
--fill random|zero	random	How don't-care (X) inputs are filled
--seed <n>	1	Random seed
--backtrack-limit <n>	1000	PODEM backtrack limit per fault
--time-limit <sec>	60	Time budget for the run
--no-drop	off	List every detecting vector for each fault

<netlist> in the default report names is the netlist path without .bench.

Examples (Windows)
powershell
# Generate test patterns for c17
.\fata-g.exe benchmarks\c17.bench

# Evaluate all faults without collapsing, using zero fill
.\fata-g.exe benchmarks\c17.bench --collapse none --fill zero

# Simulate your own vectors
.\fata-g.exe benchmarks\c17.bench --mode faultsim --vectors my_vectors.txt
Vector file format

One vector per line, one character (0, 1, x or X) per primary input, in the declared INPUT order. Whitespace is ignored and # starts a comment.

# G1 G2 G3 G6 G7
11110
001x0
Exit codes
Code	Meaning
0	Success, including runs with aborted faults
1	Usage or I/O error
2	Netlist syntax error (E01, E02, E03, E10)
3	Netlist semantic error (E04 to E09)

On an error, one line is written to stderr and no report is produced.

Report

The text report contains circuit statistics, the fault list, test generation results, coverage analysis, a detection table and the test vectors. The JSON file holds the same results under circuit, faults, atpg, coverage, detection_table and vectors.

Fault coverage: FC = D / T
Test coverage: TC = D / (T - U)
ATPG effectiveness: AE = (D + U) / T

D is detected, U is proven undetectable, A is aborted and T = D + U + A. In faultsim mode, faults not detected by the vectors are counted as aborted.

Algorithms
Parsing: a scanner produces tokens and a recursive-descent parser builds a syntax tree, then the circuit. Errors carry a code and, where applicable, a line number.
Levelization: Kahn's topological sort sets the evaluation order and gate levels, and detects combinational loops.
Lines and faults: every net is a stem, and nets with more than one destination also have branches. Each line has SA0 and SA1 faults.
Fault collapsing: structural equivalence classes are merged with union-find, keeping an input-side representative.
Fault simulation: parallel-pattern and parallel-fault simulation process up to 64 patterns or faults at once. Serial and deductive simulators are also implemented.
Random phase: batches of 64 random patterns run until a batch detects no new fault.
PODEM: remaining faults are targeted using five-valued logic (0, 1, X, D, D'), objective and backtrace, and backtracking. Branches where the fault cannot be activated or propagated are pruned. A fault is undetectable only if the search is exhausted, and aborted if a limit is reached.
X-fill and compaction: unused inputs are filled, then reverse-order fault simulation removes redundant patterns.
Project structure
main.cpp            command line and program flow
include/            header files
src/parser/         scanner and parser
src/circuit/        circuit model
src/simulation/     logic and fault simulation
src/fault/          lines, fault list, collapsing, injection, results
src/atpg/           five-valued logic, PODEM, validation, ATPG flow
src/patterns/       X-fill and compaction
src/reporting/      coverage and reports
benchmarks/         netlists
tests/              module tests
Testing
powershell
powershell -ExecutionPolicy Bypass -File .\run_integration_tests.ps1

The script builds the tool and checks c17 results, main options and exit codes.

Status

Verified on c17: 17 lines, 34 faults, 22 collapsed faults and 100% fault coverage. The larger ISCAS'85 circuits have not been benchmarked yet.

Limitations
Sequential circuits (DFF) are not supported.
vdd and gnd constants are not supported.
