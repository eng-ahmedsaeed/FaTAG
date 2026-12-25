#!/usr/bin/env python3
"""
Independent BENCH fault simulator for FaTA-G JSON reports.

This implementation is intentionally standalone: it parses the BENCH netlist,
evaluates gates, injects STEM/BRANCH stuck-at faults, and compares faulty
primary outputs against the fault-free outputs.

Supported fault line forms:
  STEM:   NET_NAME
  BRANCH: SOURCE_NET->DEST_GATE.PIN
PIN numbers in report names are one-based.
"""
from __future__ import annotations

import argparse
import json
import re
import sys
from dataclasses import dataclass
from pathlib import Path
from typing import Dict, List, Tuple


@dataclass(frozen=True)
class Gate:
    name: str
    op: str
    inputs: Tuple[str, ...]


@dataclass(frozen=True)
class Fault:
    fault_id: str
    line: str
    stuck_at: int
    vectors: Tuple[str, ...]


class BenchCircuit:
    def __init__(self, path: Path):
        self.path = path
        self.inputs: List[str] = []
        self.outputs: List[str] = []
        self.gates: List[Gate] = []
        self.driver: Dict[str, Gate] = {}
        self._parse()

    def _parse(self) -> None:
        input_re = re.compile(r"^\s*INPUT\s*\(\s*([A-Za-z0-9_]\w*)\s*\)\s*$", re.I)
        output_re = re.compile(r"^\s*OUTPUT\s*\(\s*([A-Za-z0-9_]\w*)\s*\)\s*$", re.I)
        gate_re = re.compile(r"^\s*([A-Za-z0-9_]\w*)\s*=\s*([A-Za-z]+)\s*\((.*?)\)\s*$")
        for line_no, raw in enumerate(self.path.read_text(encoding="utf-8").splitlines(), 1):
            line = raw.split("#", 1)[0].strip()
            if not line:
                continue
            m = input_re.match(line)
            if m:
                self.inputs.append(m.group(1))
                continue
            m = output_re.match(line)
            if m:
                self.outputs.append(m.group(1))
                continue
            m = gate_re.match(line)
            if m:
                name, op, args = m.groups()
                op = op.upper()
                pins = tuple(x.strip() for x in args.split(",") if x.strip())
                if not pins:
                    raise ValueError(f"Line {line_no}: gate {name} has no inputs")
                if name in self.driver or name in self.inputs:
                    raise ValueError(f"Line {line_no}: duplicate driver for {name}")
                self.gates.append(Gate(name, op, pins))
                self.driver[name] = self.gates[-1]
                continue
            raise ValueError(f"Line {line_no}: unsupported BENCH statement: {raw}")

        if not self.inputs or not self.outputs:
            raise ValueError("BENCH must declare at least one INPUT and OUTPUT")
        if len(set(self.inputs)) != len(self.inputs):
            raise ValueError("Duplicate primary input declaration")
        self._validate_and_order()

    def _validate_and_order(self) -> None:
        known = set(self.inputs)
        pending = list(self.gates)
        ordered: List[Gate] = []
        while pending:
            progressed = False
            rest = []
            for gate in pending:
                missing = [n for n in gate.inputs if n not in known]
                if not missing:
                    ordered.append(gate)
                    known.add(gate.name)
                    progressed = True
                else:
                    rest.append(gate)
            if not progressed:
                details = "; ".join(f"{g.name} waits for {g.inputs}" for g in rest)
                raise ValueError("Unresolved/cyclic gate dependencies: " + details)
            pending = rest
        self.gates = ordered
        self.driver = {g.name: g for g in ordered}
        for out in self.outputs:
            if out not in known:
                raise ValueError(f"Primary output {out} has no driver")

    @staticmethod
    def _eval_gate(op: str, values: List[int]) -> int:
        if op == "AND":
            return int(all(values))
        if op == "NAND":
            return int(not all(values))
        if op == "OR":
            return int(any(values))
        if op == "NOR":
            return int(not any(values))
        if op == "NOT":
            if len(values) != 1:
                raise ValueError("NOT requires exactly one input")
            return 1 - values[0]
        if op == "BUFF":
            if len(values) != 1:
                raise ValueError("BUFF requires exactly one input")
            return values[0]
        if op == "XOR":
            result = 0
            for value in values:
                result ^= value
            return result
        if op == "XNOR":
            result = 0
            for value in values:
                result ^= value
            return 1 - result
        raise ValueError(f"Unsupported gate type: {op}")

    def simulate(self, pattern: str, fault: Fault | None = None) -> Tuple[int, ...]:
        if len(pattern) != len(self.inputs) or any(c not in "01" for c in pattern):
            raise ValueError(
                f"Pattern {pattern!r} must contain exactly {len(self.inputs)} binary bits"
            )
        values = dict(zip(self.inputs, (int(c) for c in pattern)))

        branch = None
        stem_net = None
        if fault:
            if "->" in fault.line:
                source, destination = fault.line.split("->", 1)
                m = re.fullmatch(r"([A-Za-z0-9_]\w*)\.(\d+)", destination)
                if not m:
                    raise ValueError(
                        f"{fault.fault_id}: unsupported branch notation {fault.line!r}; "
                        "expected SOURCE->GATE.PIN"
                    )
                dest_gate, pin_text = m.groups()
                pin = int(pin_text) - 1
                gate = self.driver.get(dest_gate)
                if gate is None:
                    raise ValueError(f"{fault.fault_id}: destination gate {dest_gate} not found")
                if pin < 0 or pin >= len(gate.inputs):
                    raise ValueError(f"{fault.fault_id}: pin {pin_text} out of range for {dest_gate}")
                if gate.inputs[pin] != source:
                    raise ValueError(
                        f"{fault.fault_id}: {source}->{dest_gate}.{pin_text} does not match "
                        f"the BENCH connection at that pin ({gate.inputs[pin]})"
                    )
                branch = (dest_gate, pin)
            else:
                stem_net = fault.line
                if stem_net not in values and stem_net not in self.driver:
                    raise ValueError(f"{fault.fault_id}: stem net {stem_net} not found")

        for gate in self.gates:
            gate_inputs = []
            for pin, net in enumerate(gate.inputs):
                value = values[net]
                if fault and stem_net == net:
                    value = fault.stuck_at
                if fault and branch == (gate.name, pin):
                    value = fault.stuck_at
                gate_inputs.append(value)
            values[gate.name] = self._eval_gate(gate.op, gate_inputs)

        result = []
        for output in self.outputs:
            value = values[output]
            # A STEM fault on an output net affects its observable value too.
            if fault and stem_net == output:
                value = fault.stuck_at
            result.append(value)
        return tuple(result)

    def generate_raw_faults(self) -> List[Fault]:
        """
        Generate the uncollapsed single stuck-at fault list from the BENCH
        topology, independently of the FaTA-G detection_table.

        Model:
          * SA0 and SA1 STEM faults on every primary-input/gate-output net.
          * For a net with more than one sink, SA0 and SA1 BRANCH faults on
            each gate-input branch.
        Primary-output observation taps are not represented as branch pins
        in the supported FaTA-G line notation, so they are not emitted as
        separate branch faults.
        """
        fanouts: Dict[str, List[Tuple[str, int]]] = {}
        for gate in self.gates:
            for pin, source in enumerate(gate.inputs):
                fanouts.setdefault(source, []).append((gate.name, pin))

        nets = list(self.inputs) + [gate.name for gate in self.gates]
        generated: List[Fault] = []
        serial = 1

        def add(line: str, stuck_at: int) -> None:
            nonlocal serial
            generated.append(Fault(
                fault_id=f"RAW{serial:05d}",
                line=line,
                stuck_at=stuck_at,
                vectors=(),
            ))
            serial += 1

        for net in nets:
            add(net, 0)
            add(net, 1)

        for net in nets:
            sinks = fanouts.get(net, [])
            if len(sinks) > 1:
                for gate_name, pin in sinks:
                    branch_line = f"{net}->{gate_name}.{pin + 1}"
                    add(branch_line, 0)
                    add(branch_line, 1)

        return generated

    def fault_list_from_json(self, report: dict) -> List[Fault]:
        patterns = report.get("vectors", [])
        if not isinstance(patterns, list):
            raise ValueError("JSON field 'vectors' must be an array")
        vector_ids = {f"v{i+1:03d}": p for i, p in enumerate(patterns)}
        faults = []
        for item in report.get("detection_table", []):
            typ = str(item["type"]).upper()
            if typ not in ("SA0", "SA1"):
                raise ValueError(f"{item.get('id')}: unsupported fault type {typ}")
            refs = tuple(item.get("vectors", []))
            unknown = [v for v in refs if v not in vector_ids]
            if unknown:
                raise ValueError(f"{item.get('id')}: unknown vector references {unknown}")
            faults.append(Fault(
                fault_id=str(item["id"]),
                line=str(item["line"]),
                stuck_at=0 if typ == "SA0" else 1,
                vectors=refs,
            ))
        return faults


def run(bench_path: Path, json_path: Path, output_path: Path | None) -> int:
    circuit = BenchCircuit(bench_path)
    report = json.loads(json_path.read_text(encoding="utf-8"))
    report_faults = circuit.fault_list_from_json(report)
    patterns = report.get("vectors", [])
    if not patterns:
        raise ValueError("JSON report contains no test vectors")
    vector_map = {f"v{i+1:03d}": p for i, p in enumerate(patterns)}

    # Generate the raw fault universe from BENCH itself, without relying on
    # the report's detection_table.
    raw_faults = circuit.generate_raw_faults()

    # Simulate the good circuit once for every supplied pattern.
    good = {p: circuit.simulate(p) for p in patterns}

    # Evaluate every generated raw fault against every supplied vector.
    raw_rows = []
    raw_lookup = {}
    for fault in raw_faults:
        detected_patterns = []
        vector_checks = []
        for index, pattern in enumerate(patterns, 1):
            faulty = circuit.simulate(pattern, fault)
            detected = faulty != good[pattern]
            if detected:
                detected_patterns.append(pattern)
            vector_checks.append({
                "vector_id": f"v{index:03d}",
                "pattern": pattern,
                "good_output": "".join(map(str, good[pattern])),
                "faulty_output": "".join(map(str, faulty)),
                "detected": detected,
            })
        key = (fault.line, fault.stuck_at)
        raw_lookup[key] = {
            "fault_id": fault.fault_id,
            "line": fault.line,
            "stuck_at": fault.stuck_at,
            "detected_patterns": detected_patterns,
            "detected_by_any_pattern": bool(detected_patterns),
            "vector_checks": vector_checks,
        }
        raw_rows.append(raw_lookup[key])

    # Compare FaTA-G's reported collapsed/detected fault entries with the
    # independently generated raw-fault results.
    report_comparisons = []
    report_failures = []
    for fault in report_faults:
        key = (fault.line, fault.stuck_at)
        raw_result = raw_lookup.get(key)
        if raw_result is None:
            report_comparisons.append({
                "fault_id": fault.fault_id,
                "line": fault.line,
                "stuck_at": fault.stuck_at,
                "status": "NOT_FOUND_IN_INDEPENDENT_RAW_FAULT_LIST",
                "declared_vectors": list(fault.vectors),
            })
            report_failures.append(
                f"{fault.fault_id}: {fault.line} SA{fault.stuck_at} "
                "was not generated by the independent raw-fault model"
            )
            continue

        declared_checks = []
        for vector_id in fault.vectors:
            pattern = vector_map[vector_id]
            faulty = circuit.simulate(pattern, fault)
            passed = faulty != good[pattern]
            declared_checks.append({
                "vector_id": vector_id,
                "pattern": pattern,
                "good_output": "".join(map(str, good[pattern])),
                "faulty_output": "".join(map(str, faulty)),
                "detected": passed,
            })
            if not passed:
                report_failures.append(
                    f"{fault.fault_id}: declared detecting vector {vector_id} "
                    f"({pattern}) did not change the primary outputs"
                )

        report_comparisons.append({
            "fault_id": fault.fault_id,
            "line": fault.line,
            "stuck_at": fault.stuck_at,
            "independent_raw_fault_id": raw_result["fault_id"],
            "declared_vectors": list(fault.vectors),
            "declared_vector_checks": declared_checks,
            "independent_detected_patterns": raw_result["detected_patterns"],
            "status": "PASS" if all(c["detected"] for c in declared_checks) else "FAIL",
        })

    detected_raw = sum(row["detected_by_any_pattern"] for row in raw_rows)
    undetected_raw = len(raw_rows) - detected_raw
    passed_report_faults = sum(row["status"] == "PASS" for row in report_comparisons)
    failed_report_faults = len(report_comparisons) - passed_report_faults

    result = {
        "benchmark": str(bench_path),
        "report": str(json_path),
        "inputs": circuit.inputs,
        "outputs": circuit.outputs,
        "gate_count": len(circuit.gates),
        "pattern_count": len(patterns),
        "raw_fault_generation": {
            "method": "Independent BENCH topology generation",
            "fault_model": "single stuck-at (SA0/SA1)",
            "generated_raw_fault_count": len(raw_faults),
            "detected_raw_fault_count": detected_raw,
            "undetected_under_supplied_patterns_count": undetected_raw,
            "scope_note": (
                "Raw faults are generated from STEMs on every PI/gate-output net "
                "and BRANCHes on each gate-input sink of nets with fanout > 1. "
                "Separate primary-output tap branches are not generated."
            ),
            "raw_fault_results": raw_rows,
        },
        "fatag_report_comparison": {
            "report_fault_count": len(report_faults),
            "matched_and_passed_faults": passed_report_faults,
            "failed_or_unmatched_faults": failed_report_faults,
            "declared_detection_claims": sum(len(f.vectors) for f in report_faults),
            "failed_claims": len(report_failures),
            "fault_results": report_comparisons,
            "failures": report_failures,
        },
        "overall_pass": len(report_failures) == 0,
        "scope_note": (
            "Every independently generated raw fault was evaluated against every "
            "test vector supplied in the FaTA-G JSON. 'Undetected' means not "
            "detected by this supplied vector set, not proven untestable. "
            "This run does not by itself prove equivalence-collapsing correctness."
        ),
    }

    print("=== Independent BENCH Raw-Fault Simulation ===")
    print(f"Benchmark                    : {bench_path.name}")
    print(f"Inputs / outputs             : {len(circuit.inputs)} / {len(circuit.outputs)}")
    print(f"Gates                        : {len(circuit.gates)}")
    print(f"Supplied test patterns       : {len(patterns)}")
    print(f"Independently generated faults: {len(raw_faults)}")
    print(f"Raw faults detected          : {detected_raw}")
    print(f"Raw faults undetected*       : {undetected_raw}")
    print()
    print("=== FaTA-G Report Cross-Check ===")
    print(f"Report fault entries         : {len(report_faults)}")
    print(f"Matched and passed           : {passed_report_faults}")
    print(f"Failed / unmatched           : {failed_report_faults}")
    print(f"Failed detection claims      : {len(report_failures)}")
    print("OVERALL:", "PASS" if result["overall_pass"] else "FAIL")
    print("*Undetected under supplied patterns only; not a proof of untestability.")

    if output_path is None:
        output_path = (
            json_path.parent
            / "Python simulator report"
            / f"{bench_path.stem}_independent_validation.json"
        )
    output_path.parent.mkdir(parents=True, exist_ok=True)
    output_path.write_text(json.dumps(result, indent=2), encoding="utf-8")
    print(f"Detailed JSON saved to: {output_path}")

    return 0 if result["overall_pass"] else 1


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Independent raw-fault simulator for BENCH circuits with FaTA-G report cross-check"
    )
    parser.add_argument("bench", type=Path, help="Input ISCAS BENCH file")
    parser.add_argument("report", type=Path, help="FaTA-G JSON report")
    parser.add_argument("-o", "--output", type=Path, help="Optional custom path for detailed result JSON (default: <report folder>/Python simulator report/<benchmark>_independent_validation.json)")
    args = parser.parse_args()
    try:
        return run(args.bench, args.report, args.output)
    except Exception as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
