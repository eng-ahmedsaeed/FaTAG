
#include "GateOperations.h"

#include <stdexcept>

LogicValue evaluateGate(
    GateType type,
    const std::vector<LogicValue>& inputs
) {
    // Validate input count.
    if (type == GateType::NOT || type == GateType::BUFF) {
        if (inputs.size() != 1) {
            throw std::invalid_argument(
                "NOT and BUFF gates require exactly one input."
            );
        }
    }
    else {
        if (inputs.size() < 2) {
            throw std::invalid_argument(
                "Logic gates require at least two inputs."
            );
        }
    }

    switch (type) {

        case GateType::AND: {
            bool hasX = false;

            for (LogicValue input : inputs) {
                if (input == LogicValue::ZERO)
                    return LogicValue::ZERO;

                if (input == LogicValue::X)
                    hasX = true;
            }

            return hasX ? LogicValue::X : LogicValue::ONE;
        }

        case GateType::OR: {
            bool hasX = false;

            for (LogicValue input : inputs) {
                if (input == LogicValue::ONE)
                    return LogicValue::ONE;

                if (input == LogicValue::X)
                    hasX = true;
            }

            return hasX ? LogicValue::X : LogicValue::ZERO;
        }

        case GateType::NAND: {
            bool hasX = false;

            for (LogicValue input : inputs) {
                if (input == LogicValue::ZERO)
                    return LogicValue::ONE;

                if (input == LogicValue::X)
                    hasX = true;
            }

            return hasX ? LogicValue::X : LogicValue::ZERO;
        }

        case GateType::NOR: {
            bool hasX = false;

            for (LogicValue input : inputs) {
                if (input == LogicValue::ONE)
                    return LogicValue::ZERO;

                if (input == LogicValue::X)
                    hasX = true;
            }

            return hasX ? LogicValue::X : LogicValue::ONE;
        }

        case GateType::XOR: {
            bool result = false;

            for (LogicValue input : inputs) {
                if (input == LogicValue::X)
                    return LogicValue::X;

                if (input == LogicValue::ONE)
                    result = !result;
            }

            return result ? LogicValue::ONE : LogicValue::ZERO;
        }

        case GateType::XNOR: {
            bool result = false;

            for (LogicValue input : inputs) {
                if (input == LogicValue::X)
                    return LogicValue::X;

                if (input == LogicValue::ONE)
                    result = !result;
            }

            return result ? LogicValue::ZERO : LogicValue::ONE;
        }

        case GateType::NOT:
            if (inputs[0] == LogicValue::ZERO)
                return LogicValue::ONE;

            if (inputs[0] == LogicValue::ONE)
                return LogicValue::ZERO;

            return LogicValue::X;

        case GateType::BUFF:
            return inputs[0];
    }

    throw std::invalid_argument("Unknown gate type.");
}
