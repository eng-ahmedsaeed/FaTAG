
#include <iostream>
#include <stdexcept>
#include <vector>

#include "Circuit.h"
#include "Line.h"
#include "Fault.h"
#include "PODEM.h"

void check(bool condition, const char* message) {
    if (!condition)
        throw std::runtime_error(message);

    std::cout << "PASSED: " << message << '\n';
}

int main() {
    try {
        Circuit circuit;

        NetId A = circuit.getOrCreateNet("A");
        NetId B = circuit.getOrCreateNet("B");
        NetId NOT_A = circuit.getOrCreateNet("NOT_A");
        NetId ZERO_NET = circuit.getOrCreateNet("ZERO_NET");
        NetId N = circuit.getOrCreateNet("N");
        NetId Y = circuit.getOrCreateNet("Y");

        check(circuit.markPrimaryInput(A, 1).ok(), "Declare A");
        check(circuit.markPrimaryInput(B, 2).ok(), "Declare B");

        GateId inv = INVALID_ID;
        GateId zeroGate = INVALID_ID;
        GateId faultGate = INVALID_ID;
        GateId outputGate = INVALID_ID;

        check(circuit.addGate(
            GateType::NOT, {A}, NOT_A, inv, 3
        ).ok(), "Add NOT gate");

        check(circuit.addGate(
            GateType::AND, {A, NOT_A}, ZERO_NET, zeroGate, 4
        ).ok(), "Build always-zero signal");

        check(circuit.addGate(
            GateType::AND, {A, B}, N, faultGate, 5
        ).ok(), "Add fault-site gate");

        check(circuit.addGate(
            GateType::AND, {N, ZERO_NET}, Y, outputGate, 6
        ).ok(), "Add output gate");

        check(circuit.markPrimaryOutput(Y, 7).ok(), "Declare output");

        std::vector<GateId> cycles;
        check(circuit.finalize(cycles), "Finalize circuit");

        std::vector<Line> lines = generateLines(circuit);

        LineId faultLine = INVALID_ID;

        for (const Line& line : lines) {
            if (line.isStem() && line.source_net_id == N) {
                faultLine = line.id;
                break;
            }
        }

        check(faultLine != INVALID_ID, "Find fault stem");

        Fault fault{
            0,
            faultLine,
            LineType::STEM,
            StuckAtValue::SA0
        };

        PODEMOptions options;
        options.max_backtracks = 1;
        options.timeout_ms = 10000;

        PODEM podem(circuit, lines, options);

        PODEMResult result = podem.generateTest(fault);

        std::cout << "\nStatus: "
                  << podemStatusToString(result.status) << '\n';

        std::cout << "Backtracks: "
                  << result.backtracks << '\n';

        std::cout << "Message: "
                  << result.message << '\n';

        check(
            result.status == PODEMStatus::ABORTED,
            "PODEM aborts when backtrack limit is reached"
        );

        check(
            result.backtracks >= 1,
            "At least one backtrack was attempted"
        );

        std::cout << "\nALL BACKTRACK LIMIT TESTS PASSED\n";
        return 0;
    }
    catch (const std::exception& e) {
        std::cerr << "\nTEST FAILED: " << e.what() << '\n';
        return 1;
    }
}
