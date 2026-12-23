
#include "FaultResults.h"

#include <algorithm>
#include <stdexcept>

void FaultResults::addFault(const Fault& fault) {

    if (fault.id == INVALID_ID) {
        throw std::invalid_argument(
            "Cannot add a fault with an invalid ID."
        );
    }

    if (contains(fault.id)) {
        throw std::invalid_argument(
            "Duplicate fault ID."
        );
    }

    FaultDetection result;
    result.fault = fault;
    result.detected = false;

    fault_index_[fault.id] = results_.size();

    results_.push_back(result);
}

bool FaultResults::contains(FaultId fault_id) const {
    return fault_index_.find(fault_id) != fault_index_.end();
}

void FaultResults::recordDetection(
    FaultId fault_id,
    std::size_t pattern_index
) {
    auto it = fault_index_.find(fault_id);

    if (it == fault_index_.end()) {
        throw std::out_of_range(
            "Fault ID does not exist in FaultResults."
        );
    }

    FaultDetection& result = results_[it->second];

    result.detected = true;

    // Avoid recording the same pattern more than once.
    auto& patterns = result.detecting_pattern_indices;

    if (std::find(
            patterns.begin(),
            patterns.end(),
            pattern_index
        ) == patterns.end()) {

        patterns.push_back(pattern_index);
    }
}

const FaultDetection& FaultResults::get(
    FaultId fault_id
) const {
    auto it = fault_index_.find(fault_id);

    if (it == fault_index_.end()) {
        throw std::out_of_range(
            "Fault ID does not exist in FaultResults."
        );
    }

    return results_[it->second];
}

const std::vector<FaultDetection>& FaultResults::all() const {
    return results_;
}

std::size_t FaultResults::totalFaults() const {
    return results_.size();
}

std::size_t FaultResults::detectedFaultCount() const {
    std::size_t count = 0;

    for (const auto& result : results_) {
        if (result.detected) {
            ++count;
        }
    }

    return count;
}

std::size_t FaultResults::undetectedFaultCount() const {
    return totalFaults() - detectedFaultCount();
}

double FaultResults::detectionCoverage() const {

    if (results_.empty()) {
        return 0.0;
    }

    return 100.0 *
        static_cast<double>(detectedFaultCount()) /
        static_cast<double>(totalFaults());
}

void FaultResults::clear() {
    results_.clear();
    fault_index_.clear();
}
