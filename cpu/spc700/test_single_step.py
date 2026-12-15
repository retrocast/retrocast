"""Run all SPC700 SingleStepTests with a cycle-recording flat bus."""
import ctypes as c
import json
import os
from pathlib import Path
import sys
import unittest

READ, WRITE, IDLE = range(3)
BUS = c.CFUNCTYPE(c.c_uint8, c.c_void_p, c.c_int, c.c_uint16, c.c_uint8)
KINDS = {READ: "read", WRITE: "write", IDLE: "wait"}


class State(c.Structure):
    _fields_ = [("pc", c.c_uint16)] + [
        (r, c.c_uint8) for r in ("a", "x", "y", "sp", "psw")
    ] + [("sleeping", c.c_bool), ("stopped", c.c_bool)]


class SingleStep(unittest.TestCase):
    def run_case(self, case):
        initial = case["initial"]
        cpu = State(**{name: initial[name] for name, _ in State._fields_ if name in initial})
        ram = dict(initial["ram"])
        trace = []

        @BUS
        def bus(_, kind, address, data):
            if kind == WRITE:
                ram[address] = data
            elif kind == READ:
                data = ram.get(address, 0)
            trace.append((None if kind == IDLE else address, data, KINDS[kind]))
            return data

        expected = case["cycles"]
        self.step(c.byref(cpu), bus, None)
        # The corpus records several repetitions of the halted bus pattern.
        while (cpu.sleeping or cpu.stopped) and len(trace) < len(expected):
            self.step(c.byref(cpu), bus, None)
        actual = [[address, data if i < len(expected) and expected[i][1] is not None
                   else None, kind] for i, (address, data, kind) in enumerate(trace)]
        self.assertEqual(actual, expected, case["name"])
        for name, value in case["final"].items():
            if name != "ram":
                self.assertEqual(getattr(cpu, name), value, (case["name"], name))
        self.assertEqual(ram, dict(case["final"]["ram"]), case["name"])

    def test_corpus(self):
        corpus = os.environ.get("SPC700_SST")
        if not corpus:
            self.skipTest("set SPC700_SST to the pinned v1 directory")
        passed = cycles = 0
        for opcode in range(256):
            with self.subTest(opcode=f"{opcode:02x}"):
                cases = json.loads((Path(corpus) / f"{opcode:02x}.json").read_bytes())
                self.assertEqual(len(cases), 1000)
                for case in cases:
                    self.run_case(case)
                    cycles += len(case["cycles"])
                    passed += 1
        print(f"SPC700 SingleStepTests: {passed:,} cases, {cycles:,} cycles")


if __name__ == "__main__":
    step = c.CDLL(sys.argv.pop(1)).spc700_step
    step.argtypes = [c.POINTER(State), BUS, c.c_void_p]
    step.restype = None
    SingleStep.step = staticmethod(step)
    unittest.main()
