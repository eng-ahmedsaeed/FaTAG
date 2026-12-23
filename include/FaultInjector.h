
#ifndef FATAG_FAULT_INJECTOR_H
#define FATAG_FAULT_INJECTOR_H

#include <vector>

#include "Circuit.h"
#include "Fault.h"
#include "Line.h"
#include "Common.h"

class FaultInjector {
public:

    // Construct an injector for one target fault.
    FaultInjector(
        const Circuit& circuit,
        const std::vector<Line>& lines,
        const Fault& fault
    );

    // Apply a STEM fault when reading a net value.
    LogicValue applyToNet(
        NetId net_id,
        LogicValue original_value
    ) const;

    // Apply a BRANCH fault to a specific gate input.
    LogicValue applyToGateInput(
        GateId gate_id,
        int input_index,
        LogicValue original_value
    ) const;

    // Apply a BRANCH fault to a specific primary output.
    LogicValue applyToPrimaryOutput(
        int output_index,
        LogicValue original_value
    ) const;

private:

    const Circuit& circuit_;
    const Fault& fault_;
    const Line& line_;

    LogicValue stuckValue() const;
};

#endif // FATAG_FAULT_INJECTOR_H
