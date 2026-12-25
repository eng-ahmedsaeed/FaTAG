// Purpose: X-relaxation and X-filling of test patterns.
#ifndef FATAG_PATTERN_FILLER_H
#define FATAG_PATTERN_FILLER_H

//Provides random-number generation through std::mt19937
#include <random>

//Used to store the pattern as a vector of logic values
#include <vector>

//Provides the circuit representation
#include "Circuit.h"

//Provides the target fault information
#include "Fault.h"

//Provides circuit line information
#include "Line.h"

using Pattern = std::vector<LogicValue>;
enum class FillMode { RANDOM, ZERO };

// Turns PI values into X while the target fault is still definitely detected.
Pattern relaxPattern(const Circuit &circuit, const std::vector<Line> &lines,
                     const Fault &fault, Pattern pattern);
// Replaces every X with 0 or a random bit. Never changes a 0 or 1.
Pattern fillPattern(Pattern pattern, FillMode mode, std::mt19937 &rng);
#endif
