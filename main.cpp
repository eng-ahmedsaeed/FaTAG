// Purpose: command line, module orchestration, exit codes (spec 5.3).
#include <cmath>
#include <fstream>
#include <iostream>
#include <regex>
#include <sstream>
#include <stdexcept>
#include <string>

#include "AtpgFlow.h"
#include "FaultCollapser.h"
#include "FaultGenerator.h"
#include "LogicSimulator.h"
#include "Parser.h"
#include "Reporter.h"

namespace {

struct UsageError : std::runtime_error { using std::runtime_error::runtime_error; };

struct CliArgs {
    std::string netlist, vectors, out, json;
    bool collapse = true;
    RunOptions run;
};

unsigned long toNumber(const std::string &text, const std::string &option)
{
    if (text.empty() || text.size() > 9 || text.find_first_not_of("0123456789") != std::string::npos)
        throw UsageError("invalid value for " + option);
    return std::stoul(text);
}

CliArgs parseArgs(int argc, char **argv)
{
    CliArgs a;
    for (int i = 1; i < argc; ++i)
    {
        const std::string arg = argv[i];
        if (arg.rfind("--", 0) != 0)
        {
            if (!a.netlist.empty()) throw UsageError("more than one netlist");
            a.netlist = arg;
            continue;
        }
        if (arg == "--no-drop") { a.run.drop = false; continue; }
        if (i + 1 >= argc) throw UsageError("missing value for " + arg);
        const std::string v = argv[++i];
        if (arg == "--mode" && (v == "atpg" || v == "faultsim")) a.run.faultsim_only = v == "faultsim";
        else if (arg == "--vectors") a.vectors = v;
        else if (arg == "--out") a.out = v;
        else if (arg == "--json") a.json = v;
        else if (arg == "--collapse" && (v == "equiv" || v == "none")) a.collapse = v == "equiv";
        else if (arg == "--fill" && (v == "random" || v == "zero"))
            a.run.fill = v == "random" ? FillMode::RANDOM : FillMode::ZERO;
        else if (arg == "--seed") a.run.seed = static_cast<std::uint32_t>(toNumber(v, arg));
        else if (arg == "--backtrack-limit") a.run.backtrack_limit = toNumber(v, arg);
        else if (arg == "--time-limit") a.run.time_limit_s = static_cast<double>(toNumber(v, arg));
        else throw UsageError("invalid option " + arg + " " + v);
    }
    if (a.netlist.empty()) throw UsageError("usage: fata-g <netlist.bench> [options]");
    if (a.run.faultsim_only && a.vectors.empty()) throw UsageError("faultsim mode requires --vectors");
    if (a.run.backtrack_limit == 0) throw UsageError("--backtrack-limit must be positive");

    std::string base = a.netlist;
    if (base.size() > 6 && base.compare(base.size() - 6, 6, ".bench") == 0)
        base.resize(base.size() - 6);
    if (a.out.empty()) a.out = base + ".report.txt";
    if (a.json.empty()) a.json = base + ".report.json";
    return a;
}

std::string readFile(const std::string &path)
{
    std::ifstream in(path);
    if (!in) throw UsageError("cannot open " + path);
    std::ostringstream text;
    text << in.rdbuf();
    return text.str();
}

std::vector<Pattern> readVectors(const std::string &path, std::size_t inputs)
{
    std::istringstream in(readFile(path));
    std::vector<Pattern> patterns;
    std::string line;
    for (int number = 1; std::getline(in, line); ++number)
    {
        line = line.substr(0, line.find('#'));
        if (line.find_first_not_of(" \t\r") == std::string::npos) continue;
        try { patterns.push_back(LogicSimulator::parsePattern(line)); }
        catch (const std::invalid_argument &) { throw UsageError("bad vector at line " + std::to_string(number)); }
        if (patterns.back().size() != inputs)
            throw UsageError("wrong vector length at line " + std::to_string(number));
    }
    return patterns;
}

void writeFile(const std::string &path, const std::string &text)
{
    std::ofstream out(path);
    out << text;
    out.close();
    if (!out) throw UsageError("cannot write " + path);
}

// Maps the Parser/Scanner message to the required stderr line and exit code.
int reportNetlistError(std::string message)
{
    std::smatch m;
    if (std::regex_search(message, m, std::regex("^Lexical Error at line ([0-9]+), column [0-9]+: (.*)")))
        message = "ERROR E02 line " + m[1].str() + ": " + m[2].str();
    std::cerr << message << '\n';
    for (ErrorCode code : {ErrorCode::E01, ErrorCode::E02, ErrorCode::E03, ErrorCode::E04, ErrorCode::E05,
                           ErrorCode::E06, ErrorCode::E07, ErrorCode::E08, ErrorCode::E09, ErrorCode::E10})
        if (message.rfind(std::string("ERROR ") + errorCodeToString(code), 0) == 0)
            return static_cast<int>(exitCodeFor(code));
    return 1;
}

} // namespace

int main(int argc, char **argv)
{
    try
    {
        const CliArgs args = parseArgs(argc, argv);
        const std::string source = readFile(args.netlist);

        Circuit circuit;
        try { circuit = Parser(source).buildCircuit(); }
        catch (const std::runtime_error &e) { return reportNetlistError(e.what()); }

        const std::vector<Line> lines = generateLines(circuit);
        const std::vector<Fault> uncollapsed = generateFaults(lines);
        const CollapseResult list = collapseFaults(
            circuit, lines, uncollapsed, args.collapse ? CollapseMode::EQUIVALENCE : CollapseMode::NONE);

        std::vector<Pattern> seeds;
        if (!args.vectors.empty())
            seeds = readVectors(args.vectors, circuit.primary_inputs.size());

        const RunResult run = runFlow(circuit, lines, list.faults, args.run, seeds);

        const std::string name = args.netlist.substr(args.netlist.find_last_of("/\\") + 1);
        const ReportData data{name, circuit, lines, uncollapsed, list.faults, args.collapse, args.run, run};
        const std::string text = textReport(data);
        const std::string json = jsonReport(data);
        writeFile(args.out, text);
        writeFile(args.json, json);
        return 0;
    }
    catch (const std::exception &e)
    {
        std::cerr << "ERROR USAGE: " << e.what() << '\n';
        return 1;
    }
}