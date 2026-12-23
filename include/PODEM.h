
#ifndef FATAG_PODEM_H
#define FATAG_PODEM_H

#include <chrono>
#include <cstddef>
#include <vector>
#include <string>

#include "Circuit.h"
#include "Fault.h"
#include "Line.h"
#include "Logic5.h"

// Final result of the ATPG search.
enum class PODEMStatus {
    DETECTED,
    PROVEN_UNDETECTABLE,
    ABORTED
};

// Search limits.
struct PODEMOptions {
    std::size_t max_backtracks = 10000;
    std::size_t timeout_ms = 5000;
};

// Result for one target fault.
struct PODEMResult {
    PODEMStatus status = PODEMStatus::ABORTED;

    // PI pattern in declared primary-input order.
    // A successful detected pattern contains only ZERO and ONE.
    std::vector<Logic5Value> pattern;

    std::size_t backtracks = 0;
    std::string message;
};

class PODEM {
public:
    PODEM(
        const Circuit& circuit,
        const std::vector<Line>& lines,
        PODEMOptions options = {}
    );

    // Generate a test pattern for one stuck-at fault.
    PODEMResult generateTest(const Fault& fault);

private:
    const Circuit& circuit_;
    const std::vector<Line>& lines_;
    PODEMOptions options_;
};

const char* podemStatusToString(PODEMStatus status);

#endif // FATAG_PODEM_H
