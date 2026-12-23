
#include <iostream>
#include <vector>
#include <stdexcept>
#include <string>

#include "Circuit.h"
#include "Line.h"
#include "Fault.h"
#include "FaultSimulator.h"

using namespace std;

// --------------------------------------------------
// Helper function
// --------------------------------------------------

void check(bool condition, const string& message)
{
    if (!condition) {
        throw runtime_error("FAILED: " + message);
    }

    cout << "PASSED: " << message << '\n';
}

// --------------------------------------------------
// Main Test
// --------------------------------------------------

int main()
{
    try {

        // ==========================================
        // 1. Build Circuit
        // ==========================================

        Circuit circuit;

        NetId A  = circuit.getOrCreateNet("A");
        NetId B  = circuit.getOrCreateNet("B");
        NetId C  = circuit.getOrCreateNet("C");

        NetId Y1 = circuit.getOrCreateNet("Y1");
        NetId Y2 = circuit.getOrCreateNet("Y2");

        check(
            circuit.markPrimaryInput(A, 1).ok(),
            "Declare input A"
        );

        check(
            circuit.markPrimaryInput(B, 2).ok(),
            "Declare input B"
        );

        check(
            circuit.markPrimaryInput(C, 3).ok(),
            "Declare input C"
        );

        // Two gates sharing the same input A.
        GateId g1, g2;

        check(
            circuit.addGate(
                GateType::AND,
                {A, B},
                Y1,
                g1,
                4
            ).ok(),
            "Add AND Gate 1"
        );

        check(
            circuit.addGate(
                GateType::AND,
                {A, C},
                Y2,
                g2,
                5
            ).ok(),
            "Add AND Gate 2"
        );

        check(
            circuit.markPrimaryOutput(Y1, 6).ok(),
            "Declare output Y1"
        );

        check(
            circuit.markPrimaryOutput(Y2, 7).ok(),
            "Declare output Y2"
        );

        // ==========================================
        // 2. Finalize Circuit
        // ==========================================

        vector<GateId> cycles;

        check(
            circuit.finalize(cycles),
            "Finalize circuit"
        );

        // ==========================================
        // 3. Generate Lines
        // ==========================================

        vector<Line> lines = generateLines(circuit);

        check(!lines.empty(), "Generate circuit lines");

        LineId stem_id = INVALID_ID;
        LineId branch_id = INVALID_ID;

        // Find the stem of A and its branch to Gate 1.
        for (const Line& line : lines) {

            if (line.source_net_id != A) {
                continue;
            }

            if (line.isStem()) {
                stem_id = line.id;
            }

            if (
                line.isBranch() &&
                line.destination.type ==
                    LineDestinationType::GATE_INPUT &&
                line.destination.gate_id == g1 &&
                line.destination.input_index == 0
            ) {
                branch_id = line.id;
            }
        }

        check(stem_id != INVALID_ID, "Find A stem");

        check(
            branch_id != INVALID_ID,
            "Find A-to-AND1 branch"
        );

        // ==========================================
        // 4. Input Patterns
        // ==========================================

        // A = 1, B = 1, C = 1
        //
        // Good circuit:
        // Y1 = 1 AND 1 = 1
        // Y2 = 1 AND 1 = 1

        vector<vector<LogicValue>> patterns = {
            {
                LogicValue::ONE,
                LogicValue::ONE,
                LogicValue::ONE
            }
        };

        // ==========================================
        // 5. Test Branch SA0
        // ==========================================

        Fault branch_fault;

        branch_fault.id = 1;
        branch_fault.line_id = branch_id;
        branch_fault.line_type = LineType::BRANCH;
        branch_fault.stuck_at = StuckAtValue::SA0;

        // Keep the vector alive while the simulator uses it.
        vector<Fault> branch_faults = {
            branch_fault
        };

        FaultSimulator branch_simulator(
            circuit,
            lines,
            branch_faults
        );

        FaultResults branch_results =
            branch_simulator.simulate(patterns, false);

        check(
            branch_results.get(1).detected,
            "Branch SA0 detected"
        );

        // ==========================================
        // 6. Test Stem SA0
        // ==========================================

        Fault stem_fault;

        stem_fault.id = 2;
        stem_fault.line_id = stem_id;
        stem_fault.line_type = LineType::STEM;
        stem_fault.stuck_at = StuckAtValue::SA0;

        // Keep the vector alive while the simulator uses it.
        vector<Fault> stem_faults = {
            stem_fault
        };

        FaultSimulator stem_simulator(
            circuit,
            lines,
            stem_faults
        );

        FaultResults stem_results =
            stem_simulator.simulate(patterns, false);

        check(
            stem_results.get(2).detected,
            "Stem SA0 detected"
        );

        // ==========================================
        // 7. Final Result
        // ==========================================

        cout << "\n====================================\n";
        cout << "All branch and stem tests passed!\n";
        cout << "====================================\n";

    }
    catch (const exception& e) {

        cerr << "\n" << e.what() << '\n';

        return 1;
    }

    return 0;
}
