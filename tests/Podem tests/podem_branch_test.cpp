
#include <iostream>
#include <stdexcept>
#include <vector>

#include "Circuit.h"
#include "Line.h"
#include "Fault.h"
#include "PODEM.h"
#include "FaultSimulator.h"

void check(bool condition, const char* message) {
    if (!condition)
        throw std::runtime_error(message);
    std::cout << "PASSED: " << message << '\n';
}

void runFaultTest(
    const Circuit& circuit,
    const std::vector<Line>& lines,
    const Fault& fault,
    const char* description
) {
    PODEM podem(circuit, lines);
    PODEMResult result = podem.generateTest(fault);

    std::cout << "\n" << description << '\n';
    std::cout << "Status: "
              << podemStatusToString(result.status) << "\nPattern: ";

    for (auto value : result.pattern)
        std::cout << logic5ToString(value);

    std::cout << '\n';

    check(result.status == PODEMStatus::DETECTED,
          "PODEM detects fault");

    std::vector<LogicValue> pattern;
    for (auto value : result.pattern) {
        if (value == Logic5Value::ZERO)
            pattern.push_back(LogicValue::ZERO);
        else if (value == Logic5Value::ONE)
            pattern.push_back(LogicValue::ONE);
        else
            throw std::runtime_error("Non-binary pattern.");
    }

    std::vector<Fault> faults = {fault};
    std::vector<std::vector<LogicValue>> patterns = {pattern};

    FaultSimulator simulator(circuit, lines, faults);
    FaultResults validation = simulator.simulate(patterns, false);

    check(validation.get(fault.id).detected,
          "FaultSimulator validates fault");
}

int main() {
    try {
        Circuit circuit;

        NetId A = circuit.getOrCreateNet("A");
        NetId B = circuit.getOrCreateNet("B");
        NetId C = circuit.getOrCreateNet("C");
        NetId Y1 = circuit.getOrCreateNet("Y1");
        NetId Y2 = circuit.getOrCreateNet("Y2");
        NetId Y3 = circuit.getOrCreateNet("Y3");

        check(circuit.markPrimaryInput(A, 1).ok(), "Declare A");
        check(circuit.markPrimaryInput(B, 2).ok(), "Declare B");
        check(circuit.markPrimaryInput(C, 3).ok(), "Declare C");

        GateId g1 = INVALID_ID;
        GateId g2 = INVALID_ID;
        GateId g3 = INVALID_ID;

        check(circuit.addGate(
            GateType::AND, {A, B}, Y1, g1, 4
        ).ok(), "Add AND");

        check(circuit.addGate(
            GateType::OR, {A, C}, Y2, g2, 5
        ).ok(), "Add OR");

        check(circuit.addGate(
            GateType::BUFF, {Y1}, Y3, g3, 6
        ).ok(), "Add BUFF");

        check(circuit.markPrimaryOutput(Y1, 7).ok(), "Declare Y1 output");
        check(circuit.markPrimaryOutput(Y2, 8).ok(), "Declare Y2 output");
        check(circuit.markPrimaryOutput(Y3, 9).ok(), "Declare Y3 output");

        std::vector<GateId> cycles;
        check(circuit.finalize(cycles), "Finalize circuit");

        std::vector<Line> lines = generateLines(circuit);

        LineId inputBranch = INVALID_ID;
        LineId outputBranch = INVALID_ID;

        for (const Line& line : lines) {
            if (!line.isBranch())
                continue;

            if (line.source_net_id == A &&
                line.destination.type == LineDestinationType::GATE_INPUT &&
                line.destination.gate_id == g1 &&
                line.destination.input_index == 0) {
                inputBranch = line.id;
            }

            if (line.source_net_id == Y1 &&
                line.destination.type == LineDestinationType::PRIMARY_OUTPUT) {
                outputBranch = line.id;
            }
        }

        check(inputBranch != INVALID_ID, "Find input branch");
        check(outputBranch != INVALID_ID, "Find primary output branch");

        Fault inputSA1{
            1, inputBranch, LineType::BRANCH, StuckAtValue::SA1
        };

        Fault outputSA0{
            2, outputBranch, LineType::BRANCH, StuckAtValue::SA0
        };

        runFaultTest(
            circuit, lines, inputSA1,
            "Testing input branch SA1"
        );

        runFaultTest(
            circuit, lines, outputSA0,
            "Testing primary output branch SA0"
        );

        std::cout << "\nALL ADDITIONAL BRANCH TESTS PASSED\n";
        return 0;
    }
    catch (const std::exception& e) {
        std::cerr << "TEST FAILED: " << e.what() << '\n';
        return 1;
    }
}
