CIRCUIT STRUCTURE VALIDATION

This is a standalone white-box test for the Circuit object produced by Parser::buildCircuit().
It checks:
- Gate output/input connectivity and input pin ordering.
- Topological evaluation_order.
- Per-net levels.
- Overall circuit depth.
- Driver IDs.
- Fanout records and input indexes.

Install:
1. Copy the `Circuit_Structure_Validation` folder into D:\FATAG (or copy its contents into a folder there).
2. The folder must be alongside your existing `src` and `include` folders.
3. Run PowerShell from D:\FATAG:

   .\Circuit_Structure_Validation\run_Circuit_Structure_tests.ps1

The script compiles a separate test executable using Parser.cpp, Scanner.cpp, and circuit.cpp.
It does NOT compile or replace your main compiler.exe.

Fixture topology:
G0: Y  = XOR(N2, N1)
G1: N2 = OR(N1, C)
G2: N1 = AND(A, B)
G3: Z  = NOT(Y)

Expected evaluation order: N1, N2, Y, Z
Expected levels: A/B/C=0, N1=1, N2=2, Y=3, Z=4
Expected depth: 4

Important:
This test uses the current interface names described in the project files:
Parser(string), buildCircuit(), Circuit::findNet(), evaluation_order, levels,
depth, Gate::inputs/output, Net::driver_gate_id/fanouts.
If your checked-out project has changed these names or moved the source files,
adjust the paths/interface accordingly.
