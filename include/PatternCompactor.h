// Purpose: reverse-order fault-simulation compaction.
#ifndef FATAG_PATTERN_COMPACTOR_H
#define FATAG_PATTERN_COMPACTOR_H
#include "PatternFiller.h"

// Keeps only patterns that detect a fault not detected by a later pattern.
// The set of detected faults is unchanged. Original order is preserved.
//It returns a new vector containing only the useful patterns.
std::vector<Pattern> compactPatterns(const Circuit &circuit, const std::vector<Line> &lines,
                                     const std::vector<Fault> &faults,
                                     const std::vector<Pattern> &patterns);
#endif
