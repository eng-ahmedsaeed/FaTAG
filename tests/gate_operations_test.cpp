
#include <cassert>
#include <iostream>
#include <stdexcept>
#include <vector>

#include "GateOperations.h"

using LV = LogicValue;
using GT = GateType;

void testBasicGates() {
    // AND
    assert(evaluateGate(GT::AND, {LV::ONE, LV::ONE}) == LV::ONE);
    assert(evaluateGate(GT::AND, {LV::ONE, LV::ZERO}) == LV::ZERO);
    assert(evaluateGate(GT::AND, {LV::ONE, LV::X}) == LV::X);
    assert(evaluateGate(GT::AND, {LV::ZERO, LV::X}) == LV::ZERO);

    // OR
    assert(evaluateGate(GT::OR, {LV::ZERO, LV::ZERO}) == LV::ZERO);
    assert(evaluateGate(GT::OR, {LV::ONE, LV::ZERO}) == LV::ONE);
    assert(evaluateGate(GT::OR, {LV::ZERO, LV::X}) == LV::X);
    assert(evaluateGate(GT::OR, {LV::ONE, LV::X}) == LV::ONE);

    // NAND
    assert(evaluateGate(GT::NAND, {LV::ONE, LV::ONE}) == LV::ZERO);
    assert(evaluateGate(GT::NAND, {LV::ONE, LV::ZERO}) == LV::ONE);
    assert(evaluateGate(GT::NAND, {LV::ONE, LV::X}) == LV::X);
    assert(evaluateGate(GT::NAND, {LV::ZERO, LV::X}) == LV::ONE);

    // NOR
    assert(evaluateGate(GT::NOR, {LV::ZERO, LV::ZERO}) == LV::ONE);
    assert(evaluateGate(GT::NOR, {LV::ONE, LV::ZERO}) == LV::ZERO);
    assert(evaluateGate(GT::NOR, {LV::ZERO, LV::X}) == LV::X);
    assert(evaluateGate(GT::NOR, {LV::ONE, LV::X}) == LV::ZERO);

    // XOR
    assert(evaluateGate(GT::XOR, {LV::ZERO, LV::ZERO}) == LV::ZERO);
    assert(evaluateGate(GT::XOR, {LV::ONE, LV::ZERO}) == LV::ONE);
    assert(evaluateGate(GT::XOR, {LV::ONE, LV::ONE}) == LV::ZERO);
    assert(evaluateGate(GT::XOR, {LV::ONE, LV::X}) == LV::X);

    // XNOR
    assert(evaluateGate(GT::XNOR, {LV::ZERO, LV::ZERO}) == LV::ONE);
    assert(evaluateGate(GT::XNOR, {LV::ONE, LV::ZERO}) == LV::ZERO);
    assert(evaluateGate(GT::XNOR, {LV::ONE, LV::ONE}) == LV::ONE);
    assert(evaluateGate(GT::XNOR, {LV::ZERO, LV::X}) == LV::X);

    // NOT
    assert(evaluateGate(GT::NOT, {LV::ZERO}) == LV::ONE);
    assert(evaluateGate(GT::NOT, {LV::ONE}) == LV::ZERO);
    assert(evaluateGate(GT::NOT, {LV::X}) == LV::X);

    // BUFF
    assert(evaluateGate(GT::BUFF, {LV::ZERO}) == LV::ZERO);
    assert(evaluateGate(GT::BUFF, {LV::ONE}) == LV::ONE);
    assert(evaluateGate(GT::BUFF, {LV::X}) == LV::X);
}

void testMultipleInputs() {
    assert(evaluateGate(GT::AND, {LV::ONE, LV::ONE, LV::ONE}) == LV::ONE);
    assert(evaluateGate(GT::OR, {LV::ZERO, LV::ZERO, LV::ONE}) == LV::ONE);
    assert(evaluateGate(GT::XOR, {LV::ONE, LV::ONE, LV::ONE}) == LV::ONE);
    assert(evaluateGate(GT::XNOR, {LV::ONE, LV::ONE, LV::ONE}) == LV::ZERO);
}

void testInvalidInputCounts() {
    bool caught = false;

    try {
        evaluateGate(GT::NOT, {LV::ZERO, LV::ONE});
    } catch (const std::invalid_argument&) {
        caught = true;
    }
    assert(caught);

    caught = false;

    try {
        evaluateGate(GT::BUFF, {});
    } catch (const std::invalid_argument&) {
        caught = true;
    }
    assert(caught);

    caught = false;

    try {
        evaluateGate(GT::AND, {LV::ONE});
    } catch (const std::invalid_argument&) {
        caught = true;
    }
    assert(caught);

    caught = false;

    try {
        evaluateGate(GT::OR, {});
    } catch (const std::invalid_argument&) {
        caught = true;
    }
    assert(caught);
}

int main() {
    testBasicGates();
    testMultipleInputs();
    testInvalidInputCounts();

    std::cout << "All Gate Operations tests passed!" << std::endl;
    return 0;
}
