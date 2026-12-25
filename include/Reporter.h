// Purpose: builds the text report (spec 8.2) and the JSON companion (8.4).
#ifndef FATAG_REPORTER_H
#define FATAG_REPORTER_H
#include <string>
#include "Coverage.h"

struct ReportData {
    std::string netlist;
    const Circuit &circuit;
    const std::vector<Line> &lines;
    const std::vector<Fault> &uncollapsed;
    const std::vector<Fault> &faults;
    bool collapsed;
    const RunOptions &options;
    const RunResult &run;
};

std::string textReport(const ReportData &data);
std::string jsonReport(const ReportData &data);
#endif
