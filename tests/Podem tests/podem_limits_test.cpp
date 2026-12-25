
#include <iostream>
#include <stdexcept>
#include <vector>

#include "Circuit.h"
#include "Line.h"
#include "Fault.h"
#include "PODEM.h"

int main() {
    try {
        Circuit circuit;

        NetId input = circuit.getOrCreateNet("A");
        check:
        if (!circuit.markPrimaryInput(input, 1).ok())
            throw std::runtime_error("Failed to declare input.");

        NetId previous = input;

        // Build a long buffer chain to exercise the timeout.
        for (int i = 0; i < 3000; ++i) {
            NetId output = circuit.getOrCreateNet(
                "N" + std::to_string(i)
            );

            GateId gate = INVALID_ID;

            if (!circuit.addGate(
                    GateType::BUFF,
                    {previous},
                    output,
                    gate,
                    i + 2
                ).ok()) {
                throw std::runtime_error("Failed to add BUFF gate.");
            }

            previous = output;
        }

        if (!circuit.markPrimaryOutput(previous, 4000).ok())
            throw std::runtime_error("Failed to declare output.");

        std::vector<GateId> cycles;

        if (!circuit.finalize(cycles))
            throw std::runtime_error("Circuit finalization failed.");

        std::vector<Line> lines = generateLines(circuit);

        LineId outputStem = INVALID_ID;

        for (const Line& line : lines) {
            if (line.isStem() && line.source_net_id == previous) {
                outputStem = line.id;
                break;
            }
        }

        if (outputStem == INVALID_ID)
            throw std::runtime_error("Output stem not found.");

        Fault fault{
            0,
            outputStem,
            LineType::STEM,
            StuckAtValue::SA0
        };

        PODEMOptions options;
        options.max_backtracks = 10000;
        options.timeout_ms = 1;

        PODEM podem(circuit, lines, options);

        PODEMResult result = podem.generateTest(fault);

        std::cout << "Status: "
                  << podemStatusToString(result.status) << '\n';

        std::cout << "Message: "
                  << result.message << '\n';

        if (result.status != PODEMStatus::ABORTED) {
            throw std::runtime_error(
                "Expected PODEM to abort on timeout."
            );
        }

        std::cout << "\nTIMEOUT TEST PASSED\n";
        return 0;
    }
    catch (const std::exception& e) {
        std::cerr << "TEST FAILED: " << e.what() << '\n';
        return 1;
    }
}
