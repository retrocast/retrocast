"""Compare every opcode with the SingleStepTests/65816 v1 bus traces."""
import ctypes as c
import json
import os
from pathlib import Path
import sys
import unittest

(IDLE, OPCODE, OPERAND, READ, WRITE, VECTOR, LOCK_READ, LOCK_WRITE, LOCK_IDLE,
 DUMMY_WRITE, HALT) = range(11)
BUS = c.CFUNCTYPE(c.c_uint8, c.c_void_p, c.c_int, c.c_uint32, c.c_uint8)
OPCODES = [f"{op:02x}" for op in range(256)]
CYCLE_TYPES = {
    "dp-r-": OPCODE, "-p-r-": OPERAND, "d--r-": READ, "d--w-": WRITE,
    "---r-": IDLE, "d-vr-": VECTOR, "d--rl": LOCK_READ, "d--wl": LOCK_WRITE,
    "---rl": LOCK_IDLE, "---wl": DUMMY_WRITE, "-----": HALT,
}

class State(c.Structure):
    _fields_ = (
        [(name, c.c_uint16) for name in ("pc", "s", "a", "x", "y", "d")]
        + [(name, c.c_uint8) for name in ("p", "dbr", "pbr")]
        + [(name, c.c_bool) for name in ("e", "waiting", "stopped", "irq", "nmi",
                                        "nmi_edge", "nmi_latched", "irq_latched", "wrap_indirect_x")]
    )


def load_core(path):
    core = c.CDLL(path)
    for name in ("step", "reset"):
        function = getattr(core, f"cpu65816_{name}")
        function.argtypes = [c.POINTER(State), BUS, c.c_void_p]
        function.restype = None
    for name in ("irq", "nmi"):
        function = getattr(core, f"cpu65816_set_{name}")
        function.argtypes = [c.POINTER(State), c.c_bool]
        function.restype = None
    return core


class TestBus:
    def __init__(self, core, cpu, memory, on_cycle=None):
        self.core = core
        self.cpu = cpu
        self.memory = memory
        self.trace = []

        @BUS
        def access(_, kind, address, data):
            self.trace.append((kind, address))
            if on_cycle is not None:
                on_cycle(kind, address)
            if kind in (WRITE, LOCK_WRITE):
                memory[address] = data
            return memory.get(address, 0)

        self.access = access

    def step(self):
        self.trace.clear()
        self.core.cpu65816_step(c.byref(self.cpu), self.access, None)

    def reset(self):
        self.trace.clear()
        self.core.cpu65816_reset(c.byref(self.cpu), self.access, None)

    def irq(self, asserted):
        self.core.cpu65816_set_irq(c.byref(self.cpu), asserted)

    def nmi(self, asserted):
        self.core.cpu65816_set_nmi(c.byref(self.cpu), asserted)


class SingleStep(unittest.TestCase):
    def run_case(self, case):
        initial = case["initial"]
        cpu = State(**{name: initial[name] for name in initial if name != "ram"})
        # The corpus seeds the full stack pointer before applying E.
        if cpu.e:
            cpu.s = 0x100 | (cpu.s & 0xff)
        ram = dict(initial["ram"])
        cycles = []

        @BUS
        def bus(_, kind, address, data):
            if kind == HALT:
                cycles.append((HALT, None, None, "---"))
                return 0
            flags = (("e" if cpu.e else "-") + ("m" if cpu.p & 0x20 else "-")
                     + ("x" if cpu.p & 0x10 else "-"))
            if kind in (IDLE, LOCK_IDLE):
                data = None
            elif kind in (WRITE, LOCK_WRITE):
                ram[address] = data
            elif kind != DUMMY_WRITE:
                data = ram.get(address, 0)
            cycles.append((kind, address, data, flags))
            if data is None:
                return 0
            return data

        expected = [(CYCLE_TYPES[flags[:4] + flags[7]], address, value, flags[4:7])
                    for address, value, flags in case["cycles"]]
        self.core.cpu65816_step(c.byref(cpu), bus, None)
        if expected[0][2] in (0x44, 0x54):
            while cpu.pc == initial["pc"] and len(cycles) < len(expected):
                self.core.cpu65816_step(c.byref(cpu), bus, None)
        for name, value in case["final"].items():
            if name != "ram":
                self.assertEqual(getattr(cpu, name), value, (case["name"], name))
        self.assertEqual(ram, dict(case["final"]["ram"]), case["name"])
        self.assertEqual(cycles, expected, case["name"])

    def test_program_bank_wrap(self):
        initial = dict(pc=0xffff, s=0x1ff, a=0x5a00, x=0, y=0, d=0,
                       p=0x30, dbr=0, pbr=0xfe, e=1,
                       ram=[[0xfeffff, 0xa9], [0xfe0000, 0x80]])
        self.run_case({
            "name": "LDA immediate wraps within the program bank",
            "initial": initial,
            "final": dict(initial, pc=1, a=0x5a80, p=0xb0),
            "cycles": [[0xfeffff, 0xa9, "dp-remx-"], [0xfe0000, 0x80, "-p-remx-"]],
        })

    def test_5a22_indirect_x_pointer_wrap(self):
        cpu = State(pc=0x8000, d=0x11a, x=0xee, s=0x1ff, dbr=0x7f,
                    e=True, p=0x30, wrap_indirect_x=True)
        bus = TestBus(self.core, cpu, {0x8000: 0xa1, 0x8001: 0xf7,
                                     0x2ff: 0x34, 0x200: 0x12, 0x7f1234: 0x56})
        bus.step()
        self.assertEqual(cpu.a, 0x56)
        self.assertEqual(bus.trace[-3:], [(READ, 0x2ff), (READ, 0x200), (READ, 0x7f1234)])

    def test_indexed_store_page_cross(self):
        initial = dict(pc=0x200, s=0x1ff, a=0x4321, x=1, y=0, d=0,
                       p=0x10, dbr=0x12, pbr=0, e=0,
                       ram=[[0x200, 0x9d], [0x201, 0xff], [0x202, 0xff]])
        self.run_case({
            "name": "STA absolute,X adds the index across the data bank boundary",
            "initial": initial,
            "final": dict(initial, pc=0x203,
                          ram=initial["ram"] + [[0x130000, 0x21], [0x130001, 0x43]]),
            "cycles": [
                [0x200, 0x9d, "dp-r--x-"], [0x201, 0xff, "-p-r--x-"],
                [0x202, 0xff, "-p-r--x-"], [0x12ff00, None, "---r--x-"],
                [0x130000, 0x21, "d--w--x-"], [0x130001, 0x43, "d--w--x-"],
            ],
        })

    def test_reset_exits_stop(self):
        cpu = State(pc=0x200, pbr=0x80, dbr=0x12, d=0x4567, a=0x9876,
                    s=0x400, x=0x1234, y=0xfedc, p=0x09)
        machine = TestBus(self.core, cpu, {0x800200: 0xdb, 0xfffc: 0x34, 0xfffd: 0x12})
        machine.step()
        self.assertTrue(cpu.stopped)
        machine.irq(True)
        machine.nmi(True)
        machine.step()
        self.assertEqual(machine.trace, [(HALT, 0)])

        machine.reset()
        self.assertEqual(machine.trace, [
            (IDLE, 0x0201), (IDLE, 0x0201),
            (IDLE, 0x100), (IDLE, 0x1ff), (IDLE, 0x1fe),
            (VECTOR, 0xfffc), (VECTOR, 0xfffd),
        ])
        self.assertEqual((cpu.pbr, cpu.pc, cpu.p, cpu.s), (0, 0x1234, 0x35, 0x1fd))
        self.assertEqual((cpu.dbr, cpu.d, cpu.a, cpu.x, cpu.y), (0, 0, 0x9876, 0x34, 0xdc))
        self.assertTrue(cpu.e)
        self.assertFalse(cpu.stopped or cpu.waiting or cpu.irq_latched or cpu.nmi_latched)

    def test_irq_entry_and_cli_delay(self):
        cpu = State(pc=0x200, pbr=0x80, s=0x1ff, p=0x3c, e=True)
        # CLI, LDA #$42, followed by the address the IRQ stacks.
        memory = {0x800200: 0x58, 0x800201: 0xa9, 0x800202: 0x42,
                  0xfffe: 0x00, 0xffff: 0x60}
        machine = TestBus(self.core, cpu, memory)
        machine.irq(True)
        machine.step()
        self.assertFalse(cpu.irq_latched)
        machine.step()
        self.assertEqual(cpu.a, 0x42)
        self.assertTrue(cpu.irq_latched)
        machine.step()
        self.assertEqual(machine.trace, [
            (OPCODE, 0x800203), (IDLE, 0x800203),
            (WRITE, 0x1ff), (WRITE, 0x1fe), (WRITE, 0x1fd),
            (VECTOR, 0xfffe), (VECTOR, 0xffff),
        ])
        self.assertEqual([memory[i] for i in (0x1ff, 0x1fe, 0x1fd)], [0x02, 0x03, 0x28])
        self.assertEqual((cpu.pbr, cpu.pc, cpu.p), (0, 0x6000, 0x34))

    def test_nmi_wins_and_rti_restores_native_state(self):
        cpu = State(pc=0x200, pbr=0x80, s=0x1ff, p=0x08)
        memory = {0x800200: 0xea, 0xffea: 0x00, 0xffeb: 0x60, 0x6000: 0x40}
        machine = TestBus(self.core, cpu, memory)
        machine.nmi(True)
        machine.nmi(False)
        machine.irq(True)
        machine.step()
        self.assertEqual(machine.trace, [(OPCODE, 0x800200), (OPCODE, 0x800201)])
        self.assertTrue(cpu.irq_latched and cpu.nmi_latched)
        machine.step()
        self.assertEqual(machine.trace, [
            (OPCODE, 0x800201), (IDLE, 0x800201),
            (WRITE, 0x1ff), (WRITE, 0x1fe), (WRITE, 0x1fd), (WRITE, 0x1fc),
            (VECTOR, 0xffea), (VECTOR, 0xffeb),
        ])
        self.assertEqual([memory[i] for i in (0x1ff, 0x1fe, 0x1fd, 0x1fc)],
                         [0x80, 0x02, 0x01, 0x08])
        machine.step()
        self.assertEqual((cpu.pbr, cpu.pc, cpu.p, cpu.s), (0x80, 0x201, 0x08, 0x1ff))
        self.assertTrue(cpu.irq_latched)

    def test_irq_in_last_cycle_waits_for_next_poll(self):
        cpu = State(pc=0x200, p=0x30)

        def edge(kind, address):
            if kind == OPERAND and address == 0x201:
                machine.irq(True)

        machine = TestBus(self.core, cpu, {0x200: 0xa9, 0x201: 0, 0x202: 0xea}, edge)
        machine.step()
        self.assertFalse(cpu.irq_latched)
        machine.step()
        self.assertTrue(cpu.irq_latched)

    def test_wai_wakes_on_masked_irq(self):
        cpu = State(pc=0x200, p=0x34)
        machine = TestBus(self.core, cpu, {0x200: 0xcb, 0x201: 0xea})
        machine.step()
        self.assertTrue(cpu.waiting)
        machine.step()
        self.assertEqual(machine.trace, [(HALT, 0)])
        machine.irq(True)
        machine.step()
        self.assertEqual(machine.trace, [(IDLE, 0x201), (IDLE, 0x201)])
        self.assertFalse(cpu.waiting or cpu.irq_latched)
        machine.step()
        self.assertEqual(cpu.pc, 0x202)

    def test_corpus(self):
        corpus = os.environ.get("CPU65816_SST")
        if not corpus:
            self.skipTest("set CPU65816_SST to the SingleStepTests/65816 v1 directory")
        instructions = cycles = 0
        for opcode in OPCODES:
            for mode in ("e", "n"):
                path = Path(corpus) / f"{opcode}.{mode}.json"
                with self.subTest(opcode=opcode, mode=mode):
                    cases = json.loads(path.read_bytes())
                    self.assertEqual(len(cases), 100 if opcode in ("44", "54") else 10000)
                    for case in cases:
                        self.run_case(case)
                        cycles += sum(address is not None for address, _, _ in case["cycles"])
                    instructions += len(cases)
        print(f"SingleStepTests: {instructions:,} cases, {cycles:,} cycles")


if __name__ == "__main__":
    SingleStep.core = load_core(sys.argv.pop(1))
    unittest.main()
