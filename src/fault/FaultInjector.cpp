
#include "FaultInjector.h"

#include <algorithm>
#include <stdexcept>

namespace {

// Find the line associated with the target fault.
const Line& findFaultLine(
    const std::vector<Line>& lines,
    LineId line_id
) {
    auto it = std::find_if(
        lines.begin(),
        lines.end(),
        [line_id](const Line& line) {
            return line.id == line_id;
        }
    );

    if (it == lines.end()) {
        throw std::invalid_argument(
            "Fault references a nonexistent line."
        );
    }

    return *it;
}

} // namespace


// Constructor
FaultInjector::FaultInjector(
    const Circuit& circuit,
    const std::vector<Line>& lines,
    const Fault& fault
)
    : circuit_(circuit),
      fault_(fault),
      line_(findFaultLine(lines, fault.line_id))
{
    if (fault.id == INVALID_ID ||
        fault.line_id == INVALID_ID) {
        throw std::invalid_argument(
            "Invalid fault ID or line ID."
        );
    }

    if (line_.type != fault_.line_type) {
        throw std::invalid_argument(
            "Fault type does not match line type."
        );
    }

    if (line_.source_net_id < 0 ||
        static_cast<std::size_t>(line_.source_net_id)
            >= circuit_.nets.size()) {
        throw std::invalid_argument(
            "Fault line references an invalid net."
        );
    }
}


// Convert SA0 / SA1 into LogicValue.
LogicValue FaultInjector::stuckValue() const {

    if (fault_.stuck_at == StuckAtValue::SA0) {
        return LogicValue::ZERO;
    }

    return LogicValue::ONE;
}


// Apply a STEM fault to a net.
LogicValue FaultInjector::applyToNet(
    NetId net_id,
    LogicValue original_value
) const {

    // Only STEM faults affect the entire net.
    if (!line_.isStem()) {
        return original_value;
    }

    // Check that this is the target net.
    if (line_.source_net_id != net_id) {
        return original_value;
    }

    return stuckValue();
}


// Apply a BRANCH fault to a specific gate input.
LogicValue FaultInjector::applyToGateInput(
    GateId gate_id,
    int input_index,
    LogicValue original_value
) const {

    // Only branch faults can affect individual connections.
    if (!line_.isBranch()) {
        return original_value;
    }

    // Check destination type.
    if (line_.destination.type !=
        LineDestinationType::GATE_INPUT) {
        return original_value;
    }

    // Check exact destination.
    if (line_.destination.gate_id != gate_id ||
        line_.destination.input_index != input_index) {
        return original_value;
    }

    return stuckValue();
}


// Apply a BRANCH fault to a specific primary output.
LogicValue FaultInjector::applyToPrimaryOutput(
    int output_index,
    LogicValue original_value
) const {

    if (!line_.isBranch()) {
        return original_value;
    }

    if (line_.destination.type !=
        LineDestinationType::PRIMARY_OUTPUT) {
        return original_value;
    }

    if (line_.destination.primary_output_index != output_index) {
        return original_value;
    }

    return stuckValue();
}
