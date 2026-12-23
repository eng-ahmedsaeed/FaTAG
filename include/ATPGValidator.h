
#ifndef FATAG_ATPG_VALIDATOR_H
#define FATAG_ATPG_VALIDATOR_H

#include <string>
#include <utility>
#include <vector>

#include "Circuit.h"
#include "Fault.h"
#include "Line.h"
#include "PODEM.h"
#include "FaultResults.h"

enum class ATPGValidationStatus {
    DETECTED,
    PROVEN_UNDETECTABLE,
    ABORTED,
    VALIDATION_FAILED
};

struct ATPGFaultResult {
    Fault fault;
    ATPGValidationStatus status = ATPGValidationStatus::ABORTED;
    std::vector<LogicValue> pattern;
    std::string message;
};

struct ATPGValidationReport {
    std::vector<ATPGFaultResult> results;

    const ATPGFaultResult& get(FaultId fault_id) const;

    std::size_t totalFaults() const;
    std::size_t detectedCount() const;
};

class ATPGValidator {
public:
    ATPGValidator(
        const Circuit& circuit,
        const std::vector<Line>& lines
    );

    ATPGValidationReport validateAll(
        const std::vector<std::pair<Fault, PODEMResult>>& candidates
    ) const;

private:
    const Circuit& circuit_;
    const std::vector<Line>& lines_;

    ATPGFaultResult validateOne(
        const Fault& fault,
        const PODEMResult& candidate
    ) const;
};

const char* atpgValidationStatusToString(
    ATPGValidationStatus status
);

#endif
