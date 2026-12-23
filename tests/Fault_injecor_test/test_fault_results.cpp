
#include <iostream>
#include <cassert>
#include <cmath>
#include <stdexcept>

#include "FaultResults.h"

int main() {

    FaultResults results;

    // Create three faults.
    Fault f0{0, 0, LineType::STEM, StuckAtValue::SA0};
    Fault f1{1, 1, LineType::BRANCH, StuckAtValue::SA1};
    Fault f2{2, 2, LineType::STEM, StuckAtValue::SA1};

    // Test 1: Add faults.
    results.addFault(f0);
    results.addFault(f1);
    results.addFault(f2);

    assert(results.totalFaults() == 3);
    assert(results.contains(0));
    assert(results.contains(1));
    assert(results.contains(2));

    std::cout << "Test 1 passed: Add faults\n";

    // Test 2: Initially all faults are undetected.
    assert(results.detectedFaultCount() == 0);
    assert(results.undetectedFaultCount() == 3);

    std::cout << "Test 2 passed: Initial detection state\n";

    // Test 3: Record detections.
    results.recordDetection(0, 0);
    results.recordDetection(1, 1);
    results.recordDetection(1, 2);

    assert(results.get(0).detected);
    assert(results.get(1).detected);
    assert(!results.get(2).detected);

    std::cout << "Test 3 passed: Record detections\n";

    // Test 4: Avoid duplicate pattern indices.
    results.recordDetection(1, 1);

    assert(results.get(1).detecting_pattern_indices.size() == 2);

    std::cout << "Test 4 passed: Duplicate detection prevention\n";

    // Test 5: Detection statistics.
    assert(results.detectedFaultCount() == 2);
    assert(results.undetectedFaultCount() == 1);

    assert(std::abs(results.detectionCoverage() - 66.6666667) < 0.01);

    std::cout << "Test 5 passed: Detection statistics\n";

    // Test 6: Reject duplicate fault IDs.
    bool duplicateRejected = false;

    try {
        results.addFault(f0);
    }
    catch (const std::invalid_argument&) {
        duplicateRejected = true;
    }

    assert(duplicateRejected);

    std::cout << "Test 6 passed: Duplicate fault rejection\n";

    // Test 7: Clear all results.
    results.clear();

    assert(results.totalFaults() == 0);
    assert(results.detectedFaultCount() == 0);
    assert(results.detectionCoverage() == 0.0);

    std::cout << "Test 7 passed: Clear results\n";

    std::cout << "\nAll FaultResults tests passed!\n";

    return 0;
}
