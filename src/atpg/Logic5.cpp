
#include "Logic5.h"

#include <stdexcept>

namespace {

struct LogicPair {
    int good;
    int faulty;
};

// -1 = Unknown, 0 = ZERO, 1 = ONE

LogicPair toPair(Logic5Value value) {
    switch (value) {
        case Logic5Value::ZERO:  return {0, 0};
        case Logic5Value::ONE:   return {1, 1};
        case Logic5Value::X:     return {-1, -1};
        case Logic5Value::D:     return {1, 0};
        case Logic5Value::D_BAR: return {0, 1};
    }

    throw std::invalid_argument("Invalid Logic5 value.");
}

Logic5Value fromPair(const LogicPair& pair) {
    if (pair.good == -1 || pair.faulty == -1)
        return Logic5Value::X;

    if (pair.good == 0 && pair.faulty == 0)
        return Logic5Value::ZERO;

    if (pair.good == 1 && pair.faulty == 1)
        return Logic5Value::ONE;

    if (pair.good == 1 && pair.faulty == 0)
        return Logic5Value::D;

    if (pair.good == 0 && pair.faulty == 1)
        return Logic5Value::D_BAR;

    return Logic5Value::X;
}

int evaluateLogic3(GateType type, const std::vector<int>& inputs) {
    bool hasUnknown = false;

    switch (type) {
        case GateType::AND:
        case GateType::NAND: {
            for (int value : inputs) {
                if (value == 0)
                    return type == GateType::AND ? 0 : 1;

                if (value == -1)
                    hasUnknown = true;
            }

            if (hasUnknown) return -1;
            return type == GateType::AND ? 1 : 0;
        }

        case GateType::OR:
        case GateType::NOR: {
            for (int value : inputs) {
                if (value == 1)
                    return type == GateType::OR ? 1 : 0;

                if (value == -1)
                    hasUnknown = true;
            }

            if (hasUnknown) return -1;
            return type == GateType::OR ? 0 : 1;
        }

        case GateType::XOR:
        case GateType::XNOR: {
            int result = 0;

            for (int value : inputs) {
                if (value == -1)
                    return -1;

                if (value == 1)
                    result = !result;
            }

            if (type == GateType::XNOR)
                result = !result;

            return result;
        }

        case GateType::NOT:
            if (inputs[0] == -1) return -1;
            return !inputs[0];

        case GateType::BUFF:
            return inputs[0];
    }

    throw std::invalid_argument("Unknown gate type.");
}

} // namespace

Logic5Value logic5Not(Logic5Value value) {
    const LogicPair pair = toPair(value);

    return fromPair({
        pair.good == -1 ? -1 : !pair.good,
        pair.faulty == -1 ? -1 : !pair.faulty
    });
}

Logic5Value evaluateGate5(
    GateType type,
    const std::vector<Logic5Value>& inputs
) {
    if (type == GateType::NOT || type == GateType::BUFF) {
        if (inputs.size() != 1)
            throw std::invalid_argument(
                "NOT and BUFF require exactly one input."
            );
    } else {
        if (inputs.size() < 2)
            throw std::invalid_argument(
                "Logic gates require at least two inputs."
            );
    }

    std::vector<int> goodInputs;
    std::vector<int> faultyInputs;

    goodInputs.reserve(inputs.size());
    faultyInputs.reserve(inputs.size());

    for (Logic5Value value : inputs) {
        LogicPair pair = toPair(value);

        goodInputs.push_back(pair.good);
        faultyInputs.push_back(pair.faulty);
    }

    LogicPair result {
        evaluateLogic3(type, goodInputs),
        evaluateLogic3(type, faultyInputs)
    };

    return fromPair(result);
}

const char* logic5ToString(Logic5Value value) {
    switch (value) {
        case Logic5Value::ZERO:  return "0";
        case Logic5Value::ONE:   return "1";
        case Logic5Value::X:     return "X";
        case Logic5Value::D:     return "D";
        case Logic5Value::D_BAR: return "D_BAR";
    }

    return "INVALID";
}
