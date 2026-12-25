#include "Reporter.h"
#include <cstdio>
#include <ctime>
#include <sstream>
#include "FaultGenerator.h"

namespace {

std::string lineName(const Circuit &c, const Line &line)
{
    const std::string source = c.nets[line.source_net_id].name;
    if (line.isStem())
        return source;
    if (line.destination.type == LineDestinationType::PRIMARY_OUTPUT)
        return source + "->PO";
    const Gate &g = c.gates[line.destination.gate_id];
    return source + "->" + c.nets[g.output].name + "." + std::to_string(line.destination.input_index + 1);
}

std::string numbered(char prefix, std::size_t n)
{
    char text[32];
    std::snprintf(text, sizeof text, "%c%03zu", prefix, n);
    return text;
}

std::string bits(const Pattern &p)
{
    std::string s;
    for (LogicValue v : p)
        s += v == LogicValue::ONE ? '1' : '0';
    return s;
}

std::string quote(const std::string &s)
{
    std::string out = "\"";
    for (char c : s)
    {
        if (c == '"' || c == '\\') out += '\\';
        out += c;
    }
    return out + "\"";
}

std::map<std::string, std::size_t> gateCounts(const Circuit &c)
{
    std::map<std::string, std::size_t> n;
    for (const Gate &g : c.gates)
        ++n[gateTypeName(g.type)];
    return n;
}

const char *const kTypes[] = {"AND", "OR", "NOT", "NAND", "NOR", "XOR", "XNOR", "BUFF"};

} // namespace

std::string textReport(const ReportData &d)
{
    const Circuit &c = d.circuit;
    const CoverageSummary s = computeCoverage(c, d.lines, d.faults, d.run.states);
    auto counts = gateCounts(c);
    std::ostringstream o;
    auto row = [&o](const std::string &key, const auto &value) { o << key << " : " << value << '\n'; };

    char date[32];
    const std::time_t now = std::time(nullptr);
    std::strftime(date, sizeof date, "%Y-%m-%d %H:%M", std::localtime(&now));
    const std::string bar(53, '=');

    o << bar << "\nFaTA-G Fault Analysis Report\n";
    row("Netlist", d.netlist);
    row("Date", date);
    o << bar << "\n1. CIRCUIT STATISTICS\n";
    row("Primary inputs", c.primary_inputs.size());
    row("Primary outputs", c.primary_outputs.size());
    row("Gates", c.gates.size());
    std::string types;
    for (const char *t : kTypes)
        types += (types.empty() ? "" : " ") + std::string(t) + ":" + std::to_string(counts[t]);
    row("Gate types", types);
    row("Nets", c.nets.size());
    row("Lines", d.lines.size());
    row("Levels (max depth)", c.depth);

    o << "2. FAULT LIST\n";
    row("Uncollapsed faults", d.uncollapsed.size());
    row("Uncollapsed SA0", countFaults(d.uncollapsed, StuckAtValue::SA0));
    row("Uncollapsed SA1", countFaults(d.uncollapsed, StuckAtValue::SA1));
    row("Collapsing method", d.collapsed ? "equivalence" : "none");
    if (d.collapsed)
    {
        row("Collapsed faults", d.faults.size());
        row("Collapsed SA0", s.sa0.total);
        row("Collapsed SA1", s.sa1.total);
    }
    row("Evaluated list", d.collapsed ? "collapsed" : "uncollapsed");

    char cpu[32];
    std::snprintf(cpu, sizeof cpu, "%.2f", d.run.cpu_seconds);
    o << "3. TEST PATTERN GENERATION\n";
    row("Algorithm", d.options.faultsim_only ? "none (fault simulation)" : "PODEM");
    row("Seed", d.options.seed);
    row("Backtrack limit", d.options.backtrack_limit);
    row("Time limit (s)", d.options.time_limit_s);
    row("Patterns (before compaction)", d.run.before_compaction);
    row("Patterns (after compaction)", d.run.patterns.size());
    row("Faults detected", s.detected);
    row("Undetectable", s.undetectable);
    row("Aborted", s.aborted);
    row("CPU time (s)", cpu);

    o << "4. FAULT COVERAGE ANALYSIS\n";
    row("Fault coverage (FC)", formatPercent(s.detected, s.total()));
    row("Test coverage (TC)", formatPercent(s.detected, s.total() - s.undetectable));
    row("ATPG effectiveness (AE)", formatPercent(s.detected + s.undetectable, s.total()));
    row("SA0 fault coverage", formatPercent(s.sa0.detected, s.sa0.total));
    row("SA1 fault coverage", formatPercent(s.sa1.detected, s.sa1.total));
    std::string by_type, by_level;
    for (const auto &e : s.by_type)
        by_type += (by_type.empty() ? "" : " ") + e.first + ":" + formatPercent(e.second.detected, e.second.total);
    for (const auto &e : s.by_level)
        by_level += (by_level.empty() ? "L" : " L") + std::to_string(e.first) + ":" +
                    formatPercent(e.second.detected, e.second.total);
    row("Coverage by driver type", by_type);
    row("Coverage by level", by_level);

    o << "5. DETECTION TABLE\nFault id | Line | Type | Detecting vector(s)\n";
    for (const Fault &f : d.faults)
    {
        o << numbered('F', f.id + 1) << " | " << lineName(c, d.lines[f.line_id]) << " | "
          << (f.stuck_at == StuckAtValue::SA0 ? "SA0" : "SA1") << " |";
        const auto &hits = d.run.detections.get(f.id).detecting_pattern_indices;
        if (hits.empty())
            o << " -";
        for (std::size_t v : hits)
            o << ' ' << numbered('v', v + 1);
        o << '\n';
    }
    o << "APPENDIX A: TEST VECTORS\n";
    for (std::size_t i = 0; i < d.run.patterns.size(); ++i)
        o << numbered('v', i + 1) << ' ' << bits(d.run.patterns[i]) << '\n';
    return o.str();
}

std::string jsonReport(const ReportData &d)
{
    const Circuit &c = d.circuit;
    const CoverageSummary s = computeCoverage(c, d.lines, d.faults, d.run.states);
    auto counts = gateCounts(c);
    std::ostringstream o;
    auto pct = [](std::size_t n, std::size_t m) {
        std::string p = formatPercent(n, m);
        if (p == "N/A") return std::string("null");
        p.pop_back();
        return p;
    };

    o << "{\n\"circuit\": {\"netlist\": " << quote(d.netlist)
      << ", \"primary_inputs\": " << c.primary_inputs.size()
      << ", \"primary_outputs\": " << c.primary_outputs.size() << ", \"gates\": " << c.gates.size()
      << ", \"nets\": " << c.nets.size() << ", \"lines\": " << d.lines.size()
      << ", \"depth\": " << c.depth << ", \"gate_types\": {";
    const char *sep = "";
    for (const char *t : kTypes)
    {
        o << sep << quote(t) << ": " << counts[t];
        sep = ", ";
    }
    o << "}},\n\"faults\": {\"uncollapsed\": " << d.uncollapsed.size()
      << ", \"collapsing\": " << quote(d.collapsed ? "equivalence" : "none")
      << ", \"evaluated\": " << d.faults.size() << ", \"sa0\": " << s.sa0.total
      << ", \"sa1\": " << s.sa1.total << "},\n\"atpg\": {\"seed\": " << d.options.seed
      << ", \"backtrack_limit\": " << d.options.backtrack_limit
      << ", \"patterns_before\": " << d.run.before_compaction
      << ", \"patterns_after\": " << d.run.patterns.size() << ", \"detected\": " << s.detected
      << ", \"undetectable\": " << s.undetectable << ", \"aborted\": " << s.aborted
      << ", \"cpu_time_s\": " << d.run.cpu_seconds << "},\n\"coverage\": {\"fc\": "
      << pct(s.detected, s.total()) << ", \"tc\": " << pct(s.detected, s.total() - s.undetectable)
      << ", \"ae\": " << pct(s.detected + s.undetectable, s.total())
      << ", \"sa0\": " << pct(s.sa0.detected, s.sa0.total)
      << ", \"sa1\": " << pct(s.sa1.detected, s.sa1.total) << ", \"by_type\": {";
    sep = "";
    for (const auto &e : s.by_type)
    {
        o << sep << quote(e.first) << ": " << pct(e.second.detected, e.second.total);
        sep = ", ";
    }
    o << "}, \"by_level\": {";
    sep = "";
    for (const auto &e : s.by_level)
    {
        o << sep << quote("L" + std::to_string(e.first)) << ": " << pct(e.second.detected, e.second.total);
        sep = ", ";
    }
    o << "}},\n\"detection_table\": [";
    sep = "\n";
    for (const Fault &f : d.faults)
    {
        o << sep << "{\"id\": " << quote(numbered('F', f.id + 1))
          << ", \"line\": " << quote(lineName(c, d.lines[f.line_id]))
          << ", \"type\": " << quote(f.stuck_at == StuckAtValue::SA0 ? "SA0" : "SA1")
          << ", \"vectors\": [";
        const char *inner = "";
        for (std::size_t v : d.run.detections.get(f.id).detecting_pattern_indices)
        {
            o << inner << quote(numbered('v', v + 1));
            inner = ", ";
        }
        o << "]}";
        sep = ",\n";
    }
    o << "\n],\n\"vectors\": [";
    sep = "";
    for (const Pattern &p : d.run.patterns)
    {
        o << sep << quote(bits(p));
        sep = ", ";
    }
    o << "]\n}\n";
    return o.str();
}
