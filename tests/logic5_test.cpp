
#include "Logic5.h"
#include <string>
#include <cassert>
#include <iostream>
#include <vector>

int main() {
    using V = Logic5Value;

    assert(logic5Not(V::ZERO) == V::ONE);
    assert(logic5Not(V::ONE) == V::ZERO);
    assert(logic5Not(V::D) == V::D_BAR);
    assert(logic5Not(V::D_BAR) == V::D);

    assert(evaluateGate5(GateType::AND, {V::D, V::ONE}) == V::D);
    assert(evaluateGate5(GateType::AND, {V::D, V::ZERO}) == V::ZERO);

    assert(evaluateGate5(GateType::OR, {V::D, V::ZERO}) == V::D);
    assert(evaluateGate5(GateType::OR, {V::D, V::ONE}) == V::ONE);

    assert(evaluateGate5(GateType::XOR, {V::D, V::ZERO}) == V::D);
    assert(evaluateGate5(GateType::XNOR, {V::D, V::ZERO}) == V::D_BAR);

    assert(evaluateGate5(GateType::BUFF, {V::D_BAR}) == V::D_BAR);
// NAND and NOR
assert(evaluateGate5(GateType::NAND, {V::D, V::ONE}) == V::D_BAR);
assert(evaluateGate5(GateType::NAND, {V::D, V::ZERO}) == V::ONE);

assert(evaluateGate5(GateType::NOR, {V::D, V::ZERO}) == V::D_BAR);
assert(evaluateGate5(GateType::NOR, {V::D, V::ONE}) == V::ZERO);

// Unknown values
assert(evaluateGate5(GateType::AND, {V::X, V::ZERO}) == V::ZERO);
assert(evaluateGate5(GateType::OR, {V::X, V::ONE}) == V::ONE);
assert(evaluateGate5(GateType::AND, {V::X, V::ONE}) == V::X);
assert(evaluateGate5(GateType::OR, {V::X, V::ZERO}) == V::X);

// XOR and XNOR
assert(evaluateGate5(GateType::XOR, {V::D, V::ONE}) == V::D_BAR);
assert(evaluateGate5(GateType::XNOR, {V::D, V::ONE}) == V::D);

// NOT and BUFF
assert(evaluateGate5(GateType::NOT, {V::D}) == V::D_BAR);
assert(evaluateGate5(GateType::NOT, {V::D_BAR}) == V::D);
assert(evaluateGate5(GateType::BUFF, {V::X}) == V::X);

// String conversion
assert(std::string(logic5ToString(V::ZERO)) == "0");
assert(std::string(logic5ToString(V::D)) == "D");
assert(std::string(logic5ToString(V::D_BAR)) == "D_BAR");
    std::cout << "All Logic5 tests passed!\n";
    return 0;
}
