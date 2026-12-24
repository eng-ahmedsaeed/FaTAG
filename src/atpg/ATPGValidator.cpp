#include "ATPGValidator.h"

#include <stdexcept>
#include <unordered_set>

#include "FaultSimulator.h"

const char* atpgValidationStatusToString(
    ATPGValidationStatus status
) {
    switch (status) {
        case ATPGValidationStatus::DETECTED:
            return "Detected";

        case ATPGValidationStatus::PROVEN_UNDETECTABLE:
            return "Proven Undetectable";

        case ATPGValidationStatus::ABORTED:
            return "Aborted";

        case ATPGValidationStatus::VALIDATION_FAILED:
            return "Validation Failed";
    }

    return "Unknown";
}

const ATPGFaultResult& ATPGValidationReport::get(
    FaultId fault_id
) const {
    for (const auto& result : results) {
        if (result.fault.id == fault_id)
            return result;
    }

    throw std::out_of_range(
        "ATPGValidator: fault ID not found."
    );
}

std::size_t ATPGValidationReport::totalFaults() const {
    return results.size();
}

std::size_t ATPGValidationReport::detectedCount() const {
    std::size_t count = 0;

    for (const auto& result : results) {
        if (result.status == ATPGValidationStatus::DETECTED)
            ++count;
    }

    return count;
}

ATPGValidator::ATPGValidator(
    const Circuit& circuit,
    const std::vector<Line>& lines
)
    : circuit_(circuit),
      lines_(lines)
{
    if (circuit_.evaluation_order.size() != circuit_.gates.size()) {
        throw std::invalid_argument(
            "ATPGValidator: circuit must be finalized."
        );
    }
}

ATPGFaultResult ATPGValidator::validateOne(
    const Fault& fault,
    const PODEMResult& candidate
) const {
    ATPGFaultResult result;
    result.fault = fault;

    if (fault.id == INVALID_ID || fault.line_id == INVALID_ID) {
        throw std::invalid_argument(
            "ATPGValidator: invalid fault."
        );
    }

    if (candidate.status == PODEMStatus::PROVEN_UNDETECTABLE) {
        result.status = ATPGValidationStatus::PROVEN_UNDETECTABLE;
        result.message = candidate.message;
        return result;
    }

    if (candidate.status == PODEMStatus::ABORTED) {
        result.status = ATPGValidationStatus::ABORTED;
        result.message = candidate.message;
        return result;
    }

    if (candidate.pattern.size() != circuit_.primary_inputs.size()) {
        result.status = ATPGValidationStatus::VALIDATION_FAILED;
        result.message = "Pattern size does not match primary inputs.";
        return result;
    }

    std::vector<LogicValue> pattern;
    pattern.reserve(candidate.pattern.size());

    for (Logic5Value value : candidate.pattern) {
        if (value == Logic5Value::ZERO) {
            pattern.push_back(LogicValue::ZERO);
        }
        else if (value == Logic5Value::ONE) {
            pattern.push_back(LogicValue::ONE);
        }
        // [Stage 6 & 7 change]: accept X (don't care)
        else if (value == Logic5Value::X) {
            pattern.push_back(LogicValue::X);
        }
        else {
            result.status = ATPGValidationStatus::VALIDATION_FAILED;
            result.message = "Pattern contains an unknown or non-binary value.";
            return result;
        }
    }

    // Keep the referenced vectors alive for FaultSimulator.
    std::vector<Fault> faults = {fault};
    std::vector<std::vector<LogicValue>> patterns = {pattern};

    FaultSimulator simulator(circuit_, lines_, faults);

    // [Stage 6 & 7 change]: use the parallel-fault simulator
    FaultResults simulation = simulator.simulateParallelFault(patterns, false);

    if (simulation.get(fault.id).detected) {
        result.status = ATPGValidationStatus::DETECTED;
        result.pattern = std::move(pattern);
        result.message = "Candidate pattern verified by FaultSimulator.";
    }
    else {
        result.status = ATPGValidationStatus::VALIDATION_FAILED;
        result.message = "FaultSimulator could not confirm the candidate pattern.";
    }

    return result;
}

ATPGValidationReport ATPGValidator::validateAll(
    const std::vector<std::pair<Fault, PODEMResult>>& candidates
) const {
    ATPGValidationReport report;

    std::unordered_set<FaultId> seen;

    for (const auto& candidate : candidates) {
        const Fault& fault = candidate.first;

        if (!seen.insert(fault.id).second) {
            throw std::invalid_argument(
                "ATPGValidator: duplicate fault ID."
            );
        }

        report.results.push_back(
            validateOne(fault, candidate.second)
        );
    }

    return report;
}