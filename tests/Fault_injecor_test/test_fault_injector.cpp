
#include <iostream>
#include <cassert>

#include "FaultInjector.h"

int main() {
    Circuit circuit;

    // Create three nets with IDs 0, 1, and 2.
    for (int i = 0; i < 3; ++i) {
        Net net;
        net.id = i;
        circuit.nets.push_back(net);
    }

    // Define three lines manually for testing.
    std::vector<Line> lines;

    // Line 0: Stem connected to Net 0.
    Line stem;
    stem.id = 0;
    stem.type = LineType::STEM;
    stem.source_net_id = 0;
    lines.push_back(stem);

    // Line 1: Branch connected to Gate 5, input 0.
    Line gateBranch;
    gateBranch.id = 1;
    gateBranch.type = LineType::BRANCH;
    gateBranch.source_net_id = 0;
    gateBranch.destination.type =
        LineDestinationType::GATE_INPUT;
    gateBranch.destination.gate_id = 5;
    gateBranch.destination.input_index = 0;
    lines.push_back(gateBranch);

    // Line 2: Branch connected to Primary Output 0.
    Line outputBranch;
    outputBranch.id = 2;
    outputBranch.type = LineType::BRANCH;
    outputBranch.source_net_id = 1;
    outputBranch.destination.type =
        LineDestinationType::PRIMARY_OUTPUT;
    outputBranch.destination.primary_output_index = 0;
    lines.push_back(outputBranch);

    // Test 1: Stem SA0.
    Fault stemSA0{0, 0, LineType::STEM, StuckAtValue::SA0};
    FaultInjector injector1(circuit, lines, stemSA0);

    assert(injector1.applyToNet(0, LogicValue::ONE)
           == LogicValue::ZERO);

    assert(injector1.applyToNet(1, LogicValue::ONE)
           == LogicValue::ONE);

    std::cout << "Test 1 passed: Stem SA0\n";

    // Test 2: Branch SA0 on Gate 5, input 0.
    Fault branchSA0{1, 1, LineType::BRANCH, StuckAtValue::SA0};
    FaultInjector injector2(circuit, lines, branchSA0);

    assert(injector2.applyToGateInput(5, 0, LogicValue::ONE)
           == LogicValue::ZERO);

    assert(injector2.applyToGateInput(5, 1, LogicValue::ONE)
           == LogicValue::ONE);

    assert(injector2.applyToGateInput(6, 0, LogicValue::ONE)
           == LogicValue::ONE);

    std::cout << "Test 2 passed: Branch SA0\n";

    // Test 3: Branch SA1 on Gate 5, input 0.
    Fault branchSA1{2, 1, LineType::BRANCH, StuckAtValue::SA1};
    FaultInjector injector3(circuit, lines, branchSA1);

    assert(injector3.applyToGateInput(5, 0, LogicValue::ZERO)
           == LogicValue::ONE);

    std::cout << "Test 3 passed: Branch SA1\n";

    // Test 4: Primary Output Branch SA0.
    Fault outputSA0{3, 2, LineType::BRANCH, StuckAtValue::SA0};
    FaultInjector injector4(circuit, lines, outputSA0);

    assert(injector4.applyToPrimaryOutput(0, LogicValue::ONE)
           == LogicValue::ZERO);

    assert(injector4.applyToPrimaryOutput(1, LogicValue::ONE)
           == LogicValue::ONE);

    std::cout << "Test 4 passed: Primary Output Branch\n";

    std::cout << "\nAll FaultInjector tests passed!\n";

    return 0;
}
