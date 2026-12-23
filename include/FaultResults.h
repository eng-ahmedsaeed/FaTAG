
#ifndef FATAG_FAULT_RESULTS_H
#define FATAG_FAULT_RESULTS_H

#include <cstddef>
#include <unordered_map>
#include <vector>

#include "Fault.h"

// Results associated with one fault.
struct FaultDetection {
    Fault fault;
    bool detected = false;

    // Indices of patterns that detected this fault.
    std::vector<std::size_t> detecting_pattern_indices;
};

class FaultResults {
public:
    FaultResults() = default;

    // Add a fault before starting simulation.
    void addFault(const Fault& fault);

    // Check whether a fault ID exists.
    bool contains(FaultId fault_id) const;

    // Record that a pattern detected a fault.
    void recordDetection(
        FaultId fault_id,
        std::size_t pattern_index
    );

    // Get the result of a specific fault.
    const FaultDetection& get(FaultId fault_id) const;

    // Get all fault results.
    const std::vector<FaultDetection>& all() const;

    // Statistics.
    std::size_t totalFaults() const;
    std::size_t detectedFaultCount() const;
    std::size_t undetectedFaultCount() const;

    double detectionCoverage() const;

    // Remove all stored results.
    void clear();

private:
    std::vector<FaultDetection> results_;

    // Maps FaultId to its position in results_.
    std::unordered_map<FaultId, std::size_t> fault_index_;
};

#endif // FATAG_FAULT_RESULTS_H
