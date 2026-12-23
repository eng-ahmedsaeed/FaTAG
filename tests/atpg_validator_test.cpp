
#include <iostream>
#include <stdexcept>
#include <vector>

#include "Circuit.h"
#include "Line.h"
#include "Fault.h"
#include "PODEM.h"
#include "ATPGValidator.h"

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
        NetId Y = circuit.getOrCreateNet("Y");

        check(circuit.markPrimaryInput(A, 1).ok(), "Declare A");
        check(circuit.markPrimaryInput(B, 2).ok(), "Declare B");

        GateId gate = INVALID_ID;

        check(circuit.addGate(
            GateType::AND, {A, B}, Y, gate, 3
        ).ok(), "Add AND gate");

        check(circuit.markPrimaryOutput(Y, 4).ok(), "Declare output");

        std::vector<GateId> cycles;
        check(circuit.finalize(cycles), "Finalize circuit");

        std::vector<Line> lines = generateLines(circuit);

        LineId outputStem = INVALID_ID;

        for (const Line& line : lines) {
            if (line.isStem() && line.source_net_id == Y) {
                outputStem = line.id;
                break;
            }
        }

        check(outputStem != INVALID_ID, "Find output stem");

        Fault detectedFault{
            0, outputStem, LineType::STEM, StuckAtValue::SA0
        };

        Fault undetectableFault{
            1, outputStem, LineType::STEM, StuckAtValue::SA0
        };

        Fault abortedFault{
            2, outputStem, LineType::STEM, StuckAtValue::SA0
        };

        Fault invalidPatternFault{
            3, outputStem, LineType::STEM, StuckAtValue::SA0
        };

        PODEM podem(circuit, lines);

        PODEMResult detectedCandidate =
            podem.generateTest(detectedFault);

        check(
            detectedCandidate.status == PODEMStatus::DETECTED,
            "Generate detecting candidate"
        );

        PODEMResult undetectableCandidate;
        undetectableCandidate.status =
            PODEMStatus::PROVEN_UNDETECTABLE;
        undetectableCandidate.message = "Exhaustive search completed.";

        PODEMResult abortedCandidate;
        abortedCandidate.status = PODEMStatus::ABORTED;
        abortedCandidate.message = "Search limit reached.";

        PODEMResult invalidCandidate;
        invalidCandidate.status = PODEMStatus::DETECTED;
        invalidCandidate.pattern = {
            Logic5Value::ZERO,
            Logic5Value::ZERO
        };

        std::vector<std::pair<Fault, PODEMResult>> candidates = {
            {detectedFault, detectedCandidate},
            {undetectableFault, undetectableCandidate},
            {abortedFault, abortedCandidate},
            {invalidPatternFault, invalidCandidate}
        };

        ATPGValidator validator(circuit, lines);

        ATPGValidationReport report =
            validator.validateAll(candidates);

        check(report.totalFaults() == 4, "Report contains four faults");

        check(report.detectedCount() == 1, "One fault detected");

        check(
            report.get(0).status == ATPGValidationStatus::DETECTED,
            "Valid pattern accepted"
        );

        check(
            report.get(1).status ==
                ATPGValidationStatus::PROVEN_UNDETECTABLE,
            "Undetectable status preserved"
        );

        check(
            report.get(2).status == ATPGValidationStatus::ABORTED,
            "Aborted status preserved"
        );

        check(
            report.get(3).status ==
                ATPGValidationStatus::VALIDATION_FAILED,
            "Invalid pattern rejected by FaultSimulator"
        );

        for (const auto& result : report.results) {
            std::cout
                << "Fault " << result.fault.id
                << ": "
                << atpgValidationStatusToString(result.status)
                << '\n';
        }

        std::cout << "\nALL ATPG VALIDATOR TESTS PASSED\n";
        return 0;
    }
    catch (const std::exception& e) {
        std::cerr << "\nTEST FAILED: " << e.what() << '\n';
        return 1;
    }
}
