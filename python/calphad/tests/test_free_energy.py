#!/usr/bin/env python3
# This file is part of the MOOSE framework
# https://mooseframework.inl.gov
#
# All rights reserved, see COPYRIGHT for full restrictions
# https://github.com/idaholab/moose/blob/master/COPYRIGHT
#
# Licensed under LGPL 2.1, please see LICENSE for details
# https://www.gnu.org/licenses/lgpl-2.1.html

import io
import math
import os
import re
import subprocess
import sys
import tempfile
import unittest
from contextlib import redirect_stdout

import sympy

sys.path.insert(0, os.path.abspath(os.path.join(os.path.dirname(__file__), "..")))

import free_energy

try:
    from pycalphad import Database, calculate

    _HAS_PYCALPHAD = True
except ImportError:
    _HAS_PYCALPHAD = False


_FPARSER_IDENT_RE = re.compile(r"^[A-Za-z_][A-Za-z0-9_]*$")
_FPARSER_BUILTINS = {"if", "log", "exp", "exp2", "abs", "sqrt", "sin", "cos", "tan"}


def _tokenize_fparser(expression):
    """Tokenize a restricted FParser expression into (kind, value) tuples."""
    tokens = []
    i = 0
    n = len(expression)
    while i < n:
        c = expression[i]
        if c.isspace():
            i += 1
            continue
        if c.isdigit() or (c == "." and i + 1 < n and expression[i + 1].isdigit()):
            m = re.match(
                r"\d+(?:\.\d*)?(?:[eE][+-]?\d+)?|\.\d+(?:[eE][+-]?\d+)?",
                expression[i:],
            )
            tokens.append(("NUM", float(m.group(0))))
            i += len(m.group(0))
            continue
        if c.isalpha() or c == "_":
            m = re.match(r"[A-Za-z_][A-Za-z0-9_]*", expression[i:])
            tokens.append(("ID", m.group(0)))
            i += len(m.group(0))
            continue
        two = expression[i : i + 2]
        if two in ("<=", ">=", "!="):
            tokens.append(("OP", two))
            i += 2
            continue
        if c in "+-*/^()&,|!<>=":
            tokens.append(("OP", c))
            i += 1
            continue
        raise ValueError("Unexpected character %r in expression" % (c,))
    tokens.append(("EOF", None))
    return tokens


def _eval_fparser(expression, env):
    """Evaluate a restricted FParser arithmetic expression in Python.

    Supports ``^``, ``if(c, t, f)``, ``&``, ``|``, ``!``, ``=``, ``!=``,
    ``<``, ``<=``, ``>``, ``>=``, ``log``, ``exp``, ``exp2``, ``abs``, and ``sqrt``.
    """
    tokens = _tokenize_fparser(expression)
    pos = [0]

    def peek():
        return tokens[pos[0]]

    def consume(expected=None):
        tok = tokens[pos[0]]
        if expected is not None and tok[1] != expected:
            raise ValueError("Expected %r, got %r" % (expected, tok))
        pos[0] += 1
        return tok

    def parse_or():
        val = parse_and()
        while peek() == ("OP", "|"):
            consume("|")
            rhs = parse_and()
            val = float(bool(val) or bool(rhs))
        return val

    def parse_and():
        val = parse_eq()
        while peek() == ("OP", "&"):
            consume("&")
            rhs = parse_eq()
            val = float(bool(val) and bool(rhs))
        return val

    def parse_eq():
        val = parse_rel()
        while peek()[0] == "OP" and peek()[1] in ("=", "!="):
            op = consume()[1]
            rhs = parse_rel()
            val = float(val == rhs if op == "=" else val != rhs)
        return val

    def parse_rel():
        val = parse_add()
        while peek()[0] == "OP" and peek()[1] in ("<", "<=", ">", ">="):
            op = consume()[1]
            rhs = parse_add()
            if op == "<":
                val = float(val < rhs)
            elif op == "<=":
                val = float(val <= rhs)
            elif op == ">":
                val = float(val > rhs)
            else:
                val = float(val >= rhs)
        return val

    def parse_add():
        val = parse_mul()
        while peek()[0] == "OP" and peek()[1] in ("+", "-"):
            op = consume()[1]
            rhs = parse_mul()
            val = val + rhs if op == "+" else val - rhs
        return val

    def parse_mul():
        val = parse_unary()
        while peek()[0] == "OP" and peek()[1] in ("*", "/"):
            op = consume()[1]
            rhs = parse_unary()
            val = val * rhs if op == "*" else val / rhs
        return val

    def parse_unary():
        if peek() == ("OP", "+"):
            consume("+")
            return parse_unary()
        if peek() == ("OP", "-"):
            consume("-")
            return -parse_unary()
        if peek() == ("OP", "!"):
            consume("!")
            return float(not bool(parse_unary()))
        return parse_pow()

    def parse_pow():
        base = parse_primary()
        if peek() == ("OP", "^"):
            consume("^")
            exp_val = parse_unary()
            return base**exp_val
        return base

    def parse_primary():
        kind, val = peek()
        if kind == "NUM":
            consume()
            return val
        if kind == "ID":
            consume()
            if peek() == ("OP", "("):
                consume("(")
                args = []
                if peek() != ("OP", ")"):
                    args.append(parse_or())
                    while peek() == ("OP", ","):
                        consume(",")
                        args.append(parse_or())
                consume(")")
                if val == "if":
                    return args[1] if args[0] else args[2]
                if val == "log":
                    return math.log(args[0])
                if val == "exp":
                    return math.exp(args[0])
                if val == "exp2":
                    return 2.0 ** args[0]
                if val == "abs":
                    return abs(args[0])
                if val == "sqrt":
                    return math.sqrt(args[0])
                raise ValueError("Unsupported function %r" % (val,))
            return float(env[val])
        if kind == "OP" and val == "(":
            consume("(")
            inner = parse_or()
            consume(")")
            return inner
        raise ValueError("Unexpected token %r" % ((kind, val),))

    result = parse_or()
    if peek()[0] != "EOF":
        raise ValueError("Trailing token %r" % (peek(),))
    return result


def _parse_material_blocks(text):
    """Extract parameter dictionaries keyed by block name from exported text."""
    blocks = {}
    current = None
    for line in text.splitlines():
        stripped = line.strip()
        if stripped == "[]":
            current = None
        elif stripped.startswith("[") and stripped.endswith("]"):
            current = stripped[1:-1]
            blocks[current] = {}
        elif current is not None and "=" in stripped:
            key, value = stripped.split("=", 1)
            blocks[current][key.strip()] = value.strip().strip("'")
    return blocks


class _FakeSpecies:
    def __init__(self, escaped_name):
        self.escaped_name = escaped_name


class _FakeSiteFraction(sympy.Symbol):
    def __new__(cls, phase_name, sublattice_index, escaped_name):
        obj = super().__new__(
            cls, "Y(%s,%d,%s)" % (phase_name, sublattice_index, escaped_name)
        )
        obj.phase_name = phase_name
        obj.sublattice_index = sublattice_index
        obj.species = _FakeSpecies(escaped_name)
        return obj


class TestFreeEnergyFormatting(unittest.TestCase):
    def testSiteFractionName(self):
        self.assertEqual(free_energy.site_fraction_name("ALPHA", 0, "A"), "ALPHA_0A")
        self.assertEqual(free_energy.site_fraction_name("SIGMA", 2, "FE"), "SIGMA_2FE")
        self.assertEqual(
            free_energy.site_fraction_name("IONIC_LIQ", 0, "FE_POS2"),
            "IONIC_LIQ_0FE_POS2",
        )
        self.assertEqual(
            free_energy.site_fraction_name("BCC-A2", 0, "FE"), "BCC_A2_0FE"
        )
        self.assertEqual(
            free_energy.site_fraction_name("2PHASE", 0, "FE"), "Y_2PHASE_0FE"
        )
        self.assertEqual(
            free_energy.site_fraction_name("PHASE", 1, "A.1"), "PHASE_1A_1"
        )

    def testRenameVariablesAndCollisionAvoidance(self):
        t = sympy.Symbol("T")
        y_a = _FakeSiteFraction("MAG", 0, "A")
        y_b = _FakeSiteFraction("MAG", 0, "B")
        ast = sympy.Piecewise((y_a**2, (y_a - y_b) ** 2 <= 0.5), (t * y_b, True))

        replaced, var_names = free_energy.rename_variables(
            ast,
            [t, y_a, y_b],
            site_fraction_cls=_FakeSiteFraction,
            symbol_cls=sympy.Symbol,
        )
        self.assertEqual(var_names, ["T", "MAG_0A", "MAG_0B"])
        expr_str = free_energy.fparser(replaced)
        self.assertEqual(expr_str, "if((MAG_0A - MAG_0B)^2 <= 0.5,MAG_0A^2,MAG_0B*T)")
        self.assertNotIn("**", expr_str)
        self.assertNotIn("Y(", expr_str)

        # Two species sanitizing to the same base identifier stay distinct
        y_dot = _FakeSiteFraction("P", 0, "A.1")
        y_und = _FakeSiteFraction("P", 0, "A_1")
        replaced_col, col_names = free_energy.rename_variables(
            y_dot + 2 * y_und,
            [y_dot, y_und],
            site_fraction_cls=_FakeSiteFraction,
            symbol_cls=sympy.Symbol,
        )
        self.assertEqual(col_names, ["P_0A_1", "P_0A_1_1"])
        self.assertEqual(free_energy.fparser(replaced_col), "P_0A_1 + 2*P_0A_1_1")

    def testFormatMaterialBlock(self):
        block = free_energy.format_material_block(
            "ALPHA", "-10.0*T*ALPHA_0A", ["T", "ALPHA_0A"]
        )
        blocks = _parse_material_blocks(block)
        self.assertEqual(list(blocks.keys()), ["F_ALPHA"])
        params = blocks["F_ALPHA"]
        self.assertEqual(params["type"], "DerivativeParsedMaterial")
        self.assertEqual(params["property_name"], "F_ALPHA")
        self.assertEqual(params["expression"], "-10.0*T*ALPHA_0A")
        self.assertEqual(params["coupled_variables"], "T ALPHA_0A")
        self.assertNotIn("args", params)
        self.assertNotIn("function", params)

    def testPhaseNameSanitized(self):
        # A phase name may contain characters FParser rejects in an identifier, and
        # the property name is referenced from downstream FParser expressions
        block = free_energy.format_material_block("BCC-A2", "-10.0*T", ["T"])
        blocks = _parse_material_blocks(block)
        self.assertEqual(list(blocks.keys()), ["F_BCC_A2"])
        self.assertEqual(blocks["F_BCC_A2"]["property_name"], "F_BCC_A2")

        # A leading digit is already guarded by the 'F_' prefix
        blocks = _parse_material_blocks(
            free_energy.format_material_block("2PHASE", "-10.0*T", ["T"])
        )
        self.assertEqual(list(blocks.keys()), ["F_2PHASE"])
        self.assertRegex(blocks["F_2PHASE"]["property_name"], _FPARSER_IDENT_RE)

    def testMainMissingArgs(self):
        buf = io.StringIO()
        with redirect_stdout(buf):
            rc = free_energy.main(["free_energy.py"])
        self.assertEqual(rc, 1)
        self.assertIn("usage:", buf.getvalue())


_DEMO_TDB = """
$ Made-up numbers, for testing the export only
ELEMENT VA VACUUM 0 0 0 !
ELEMENT A BCC 50 0 0 !
ELEMENT B BCC 50 0 0 !
TYPE_DEFINITION % SEQ * !
TYPE_DEFINITION M GES A_P_D MAG MAGNETIC -1 0.4 !
PHASE ALPHA % 1 1 !
CONSTITUENT ALPHA :A,B: !
PARAMETER G(ALPHA,A;0) 298.15 -10*T; 6000 N !
PARAMETER G(ALPHA,B;0) 298.15 -20*T; 6000 N !
PARAMETER L(ALPHA,A,B;0) 298.15 5000; 6000 N !
PHASE BETA % 1 1 !
CONSTITUENT BETA :A,B: !
PARAMETER G(BETA,A;0) 298.15 1000-10*T; 6000 N !
PARAMETER G(BETA,B;0) 298.15 1000-20*T; 6000 N !
PHASE MAG %M 1 1 !
CONSTITUENT MAG :A,B: !
PARAMETER G(MAG,A;0) 298.15 -10*T; 6000 N !
PARAMETER G(MAG,B;0) 298.15 -20*T; 6000 N !
PARAMETER TC(MAG,A;0) 298.15 1000; 6000 N !
PARAMETER BMAGN(MAG,A;0) 298.15 2; 6000 N !
PARAMETER BMAGN(MAG,A,B;2) 298.15 1; 6000 N !
"""


_EDGE_TDB = """
ELEMENT VA VACUUM 0 0 0 !
ELEMENT FE BCC_A2 55.845 0 0 !
ELEMENT O GAS 15.999 0 0 !
SPECIES FE+2 FE1/+2 !
SPECIES O-2 O1/-2 !
TYPE_DEFINITION % SEQ * !
PHASE IONIC_LIQ:Y % 2 1 1 !
CONSTITUENT IONIC_LIQ:Y :FE+2:O-2: !
PARAMETER G(IONIC_LIQ,FE+2:O-2;0) 298.15 -10000 - 5*T + 2*P; 1000 Y
                                         -12000 - 3*T + 2*P; 6000 N !
PHASE BCC-A2 % 1 1 !
CONSTITUENT BCC-A2 :FE,VA: !
PARAMETER G(BCC-A2,FE;0) 298.15 -10*T; 6000 N !
PARAMETER G(BCC-A2,VA;0) 298.15 0; 6000 N !
PHASE 2PHASE % 1 1 !
CONSTITUENT 2PHASE :FE,VA: !
PARAMETER G(2PHASE,FE;0) 298.15 -15*T; 6000 N !
PARAMETER G(2PHASE,VA;0) 298.15 0; 6000 N !
"""


@unittest.skipUnless(_HAS_PYCALPHAD, "pycalphad is not installed")
class TestFreeEnergyPycalphad(unittest.TestCase):
    def _assertValidBlock(self, params, expected_property):
        self.assertEqual(params["type"], "DerivativeParsedMaterial")
        self.assertEqual(params["property_name"], expected_property)
        # Downstream materials name this property inside an FParser expression
        self.assertRegex(params["property_name"], _FPARSER_IDENT_RE)
        self.assertIn("expression", params)
        self.assertIn("coupled_variables", params)
        self.assertNotIn("args", params)
        self.assertNotIn("function", params)

        expr = params["expression"]
        coupled = params["coupled_variables"].split()
        self.assertNotIn("**", expr)
        self.assertNotIn("==", expr)
        self.assertNotIn("Y(", expr)
        for var in coupled:
            self.assertRegex(var, _FPARSER_IDENT_RE)

        # Every non-builtin identifier in expression must appear in coupled_variables
        expr_ids = {
            val for kind, val in _tokenize_fparser(expr) if kind == "ID"
        } - _FPARSER_BUILTINS
        self.assertTrue(
            expr_ids <= set(coupled),
            "Undeclared identifiers in expression: %s"
            % sorted(expr_ids - set(coupled)),
        )

    def testDemoPhasesAndNumericalEquivalence(self):
        db = Database(_DEMO_TDB)
        exported = "\n".join(
            free_energy.export_phase(db, p) for p in ("ALPHA", "BETA", "MAG")
        )
        blocks = _parse_material_blocks(exported)
        self.assertEqual(set(blocks.keys()), {"F_ALPHA", "F_BETA", "F_MAG"})

        # Property names must be unique across exported phases
        prop_names = [blocks[k]["property_name"] for k in blocks]
        self.assertEqual(len(prop_names), len(set(prop_names)))

        for phase in ("ALPHA", "BETA", "MAG"):
            params = blocks["F_%s" % phase]
            self._assertValidBlock(params, "F_%s" % phase)
            self.assertEqual(
                params["coupled_variables"],
                "T %s_0A %s_0B" % (phase, phase),
            )

            # Evaluate exported FParser expression and compare against pycalphad
            for temp in (500.0, 1000.0, 1200.0):
                for y_a in (0.2, 0.5, 0.8):
                    y_b = 1.0 - y_a
                    calc = calculate(
                        db,
                        ["A", "B", "VA"],
                        phase,
                        T=temp,
                        P=101325.0,
                        points=[[y_a, y_b]],
                    )
                    expected_gm = float(calc.GM.values.flat[0])
                    env = {
                        "T": temp,
                        "%s_0A" % phase: y_a,
                        "%s_0B" % phase: y_b,
                    }
                    actual_gm = _eval_fparser(params["expression"], env)
                    # Both sides evaluate the same algebraic form in double precision
                    # but group the terms differently, so only rounding separates
                    # them. The relative part (1e-10, three decades above the 1e-16
                    # machine epsilon) covers the Gibbs energies of order 1e4 J/mol
                    # produced here; the absolute floor keeps the check meaningful
                    # where the energy passes through zero and the relative bound
                    # would collapse.
                    self.assertAlmostEqual(
                        actual_gm,
                        expected_gm,
                        delta=max(1e-9, 1e-10 * abs(expected_gm)),
                    )

    def testIonicPressureAndSpecialPhaseNames(self):
        db = Database(_EDGE_TDB)
        blocks = _parse_material_blocks(
            "\n".join(free_energy.export_phase(db, p) for p in db.phases)
        )
        self.assertEqual(
            set(blocks.keys()),
            {"F_IONIC_LIQ", "F_BCC_A2", "F_2PHASE"},
        )
        self._assertValidBlock(blocks["F_IONIC_LIQ"], "F_IONIC_LIQ")
        self.assertEqual(
            blocks["F_IONIC_LIQ"]["coupled_variables"],
            "P T IONIC_LIQ_0FE_POS2 IONIC_LIQ_1O_NEG2",
        )
        # The database phase is named BCC-A2; '-' is not valid in a property name
        self._assertValidBlock(blocks["F_BCC_A2"], "F_BCC_A2")
        self.assertEqual(
            blocks["F_BCC_A2"]["coupled_variables"],
            "T BCC_A2_0FE BCC_A2_0VA",
        )
        self._assertValidBlock(blocks["F_2PHASE"], "F_2PHASE")
        self.assertEqual(
            blocks["F_2PHASE"]["coupled_variables"],
            "T Y_2PHASE_0FE Y_2PHASE_0VA",
        )

    def testCliExecutionAndErrors(self):
        with tempfile.TemporaryDirectory() as tmpdir:
            tdb_path = os.path.join(tmpdir, "demo.tdb")
            with open(tdb_path, "w", encoding="utf-8") as handle:
                handle.write(_DEMO_TDB)

            # Standalone script invocation without PYTHONPATH
            script = os.path.abspath(free_energy.__file__)
            env = {k: v for k, v in os.environ.items() if k != "PYTHONPATH"}
            proc = subprocess.run(
                [sys.executable, script, tdb_path, "ALPHA", "MAG"],
                capture_output=True,
                text=True,
                env=env,
                check=False,
            )
            self.assertEqual(proc.returncode, 0, proc.stderr)
            blocks = _parse_material_blocks(proc.stdout)
            self.assertEqual(list(blocks.keys()), ["F_ALPHA", "F_MAG"])
            self._assertValidBlock(blocks["F_ALPHA"], "F_ALPHA")
            self._assertValidBlock(blocks["F_MAG"], "F_MAG")

            # Omitting phase arguments exports every phase in the database
            buf = io.StringIO()
            with redirect_stdout(buf):
                rc = free_energy.main(["free_energy.py", tdb_path])
            self.assertEqual(rc, 0)
            all_blocks = _parse_material_blocks(buf.getvalue())
            self.assertEqual(set(all_blocks.keys()), {"F_ALPHA", "F_BETA", "F_MAG"})

            # Unknown phase exits non-zero and prints available phases
            buf = io.StringIO()
            with redirect_stdout(buf):
                rc = free_energy.main(["free_energy.py", tdb_path, "NONEXISTENT"])
            self.assertEqual(rc, 1)
            self.assertIn("ALPHA", buf.getvalue())

            # Missing database file exits non-zero cleanly
            buf = io.StringIO()
            with redirect_stdout(buf):
                rc = free_energy.main(
                    ["free_energy.py", os.path.join(tmpdir, "missing.tdb")]
                )
            self.assertEqual(rc, 1)
            self.assertIn("Error opening database file.", buf.getvalue())


if __name__ == "__main__":
    unittest.main(module=__name__, verbosity=2)
