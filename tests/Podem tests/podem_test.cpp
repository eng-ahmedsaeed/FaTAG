
#include <iostream>
#include <stdexcept>
#include <vector>

#include "Circuit.h"
#include "Line.h"
#include "Fault.h"
#include "PODEM.h"
#include "FaultSimulator.h"

void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }

    std::cout << "PASSED: " << message << '\n' << std::flush;
}

bool validatePattern(
    const Circuit& circuit,
    const std::vector<Line>& lines,
    const PODEMResult& result,
    const Fault& fault
) {
    std::cout << "  V1: Enter validation\n" << std::flush;

    if (result.status != PODEMStatus::DETECTED) {
        std::cout << "  V1 FAILED: PODEM did not detect fault\n";
        return false;
    }

    std::vector<LogicValue> pattern;
    pattern.reserve(result.pattern.size());

    for (Logic5Value value : result.pattern) {
        if (value == Logic5Value::ZERO) {
            pattern.push_back(LogicValue::ZERO);
        }
        else if (value == Logic5Value::ONE) {
            pattern.push_back(LogicValue::ONE);
        }
        else {
            throw std::runtime_error(
                "PODEM returned a non-binary pattern."
            );
        }
    }

    std::cout << "  V2: Pattern converted\n" << std::flush;

    if (pattern.size() != circuit.primary_inputs.size()) {
        throw std::runtime_error("Pattern size mismatch.");
    }

    std::vector<Fault> validationFaults;
    validationFaults.push_back(fault);

    std::cout << "  V3: Before simulator construction\n" << std::flush;

    FaultSimulator simulator(
        circuit,
        lines,
        validationFaults
    );

    std::cout << "  V4: Simulator constructed\n" << std::flush;

    std::vector<std::vector<LogicValue>> patterns;
    patterns.push_back(pattern);

    std::cout << "  V5: Before simulation\n" << std::flush;

    FaultResults validation = simulator.simulate(patterns, false);

    std::cout << "  V6: Simulation completed\n" << std::flush;

    return validation.get(fault.id).detected;
}

int main() {
    try {
        std::cout << "========== PODEM TEST ==========\n";

        // 1. Build circuit:
        // Y = A AND B

        Circuit circuit;

        NetId A = circuit.getOrCreateNet("A");
        NetId B = circuit.getOrCreateNet("B");
        NetId Y = circuit.getOrCreateNet("Y");

        check(
            circuit.markPrimaryInput(A, 1).ok(),
            "Declare input A"
        );

        check(
            circuit.markPrimaryInput(B, 2).ok(),
            "Declare input B"
        );

        GateId gate = INVALID_ID;

        check(
            circuit.addGate(
                GateType::AND,
                {A, B},
                Y,
                gate,
                3
            ).ok(),
            "Add AND gate"
        );

        check(
            circuit.markPrimaryOutput(Y, 4).ok(),
            "Declare output Y"
        );

        std::vector<GateId> cycles;

        check(
            circuit.finalize(cycles),
            "Finalize circuit"
        );

        // 2. Generate lines.

        std::vector<Line> lines = generateLines(circuit);

        check(!lines.empty(), "Generate lines");

        auto findStem = [&](NetId net) -> LineId {
            for (const Line& line : lines) {
                if (line.source_net_id == net && line.isStem()) {
                    return line.id;
                }
            }

            return INVALID_ID;
        };

        LineId outputStem = findStem(Y);
        LineId inputStem = findStem(A);

        check(outputStem != INVALID_ID, "Find output stem");
        check(inputStem != INVALID_ID, "Find input stem");

        // 3. Define faults.

        Fault outputFault{
            0,
            outputStem,
            LineType::STEM,
            StuckAtValue::SA0
        };

        Fault inputFault{
            1,
            inputStem,
            LineType::STEM,
            StuckAtValue::SA1
        };

        // 4. Run PODEM.

        PODEM podem(circuit, lines);

        std::cout << "\nTesting output SA0...\n";

        PODEMResult outputResult =
            podem.generateTest(outputFault);

        std::cout << "Status: "
                  << podemStatusToString(outputResult.status)
                  << "\n";

        std::cout << "Pattern: ";

        for (Logic5Value value : outputResult.pattern) {
            std::cout << logic5ToString(value);
        }

        std::cout << "\nBacktracks: "
                  << outputResult.backtracks << "\n";

        check(
            outputResult.status == PODEMStatus::DETECTED,
            "PODEM detects output SA0"
        );

        std::cout << "\nTesting input SA1...\n";

        PODEMResult inputResult =
            podem.generateTest(inputFault);

        std::cout << "Status: "
                  << podemStatusToString(inputResult.status)
                  << "\n";

        std::cout << "Pattern: ";

        for (Logic5Value value : inputResult.pattern) {
            std::cout << logic5ToString(value);
        }

        std::cout << "\nBacktracks: "
                  << inputResult.backtracks << "\n";

        check(
            inputResult.status == PODEMStatus::DETECTED,
            "PODEM detects input SA1"
        );

        // 5. Validate patterns using Stage 4 FaultSimulator.

        std::cout << "\nValidating output SA0...\n";

        check(
            validatePattern(
                circuit,
                lines,
                outputResult,
                outputFault
            ),
            "FaultSimulator validates output SA0"
        );

        std::cout << "\nValidating input SA1...\n";

        check(
            validatePattern(
                circuit,
                lines,
                inputResult,
                inputFault
            ),
            "FaultSimulator validates input SA1"
        );

        std::cout << "\n========== ALL PODEM TESTS PASSED ==========\n";

        return 0;
    }
    catch (const std::exception& e) {
        std::cerr << "\nTEST FAILED: "
                  << e.what() << '\n';

        return 1;
    }
}
