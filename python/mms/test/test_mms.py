#!/usr/bin/env python3
# This file is part of the MOOSE framework
# https://mooseframework.inl.gov
#
# All rights reserved, see COPYRIGHT for full restrictions
# https://github.com/idaholab/moose/blob/master/COPYRIGHT
#
# Licensed under LGPL 2.1, please see LICENSE for details
# https://www.gnu.org/licenses/lgpl-2.1.html

import unittest
import mms
from sympy import Abs, And, Eq, Ne, Not, Or, Piecewise, Symbol, sin


class TestMMS(unittest.TestCase):

    def testBasic(self):
        f, s = mms.evaluate("div(grad(u))", "x**3")
        fs = mms.fparser(f)
        self.assertEqual(fs, "6*x")

        ss = mms.fparser(s)
        self.assertEqual(ss, "x^3")

    def testEvaluate(self):
        f, _ = mms.evaluate(
            "diff(h, t) + div(u*h) + div(grad(r*h))",
            "cos(x*y*t)",
            variable="h",
            scalars=["r"],
            vectors=["u"],
        )

        s = mms.fparser(f)
        self.assertEqual(
            s,
            "-x^2*r*t^2*cos(x*y*t) - x*y*sin(x*y*t) - x*t*u_y*sin(x*y*t) - "
            "y^2*r*t^2*cos(x*y*t) - y*t*u_x*sin(x*y*t)",
        )

        s = mms.moosefunction(f)
        self.assertEqual(
            s,
            "-std::pow(p(0), 2)*_r*std::pow(t, 2)*std::cos(p(0)*p(1)*t) - "
            "p(0)*p(1)*std::sin(p(0)*p(1)*t) - p(0)*t*_u(1)*std::sin(p(0)*p(1)*t) "
            "- std::pow(p(1), 2)*_r*std::pow(t, 2)*std::cos(p(0)*p(1)*t) - "
            "p(1)*t*_u(0)*std::sin(p(0)*p(1)*t)",
        )

    def testCylindricalEvaluate(self):
        f, _ = mms.evaluate(
            "div(u)",
            "r*phi*z*(e_i+e_j+e_k)",
            transformation="cylindrical",
            coordinate_names=("r", "phi", "z"),
        )
        s = mms.fparser(f)

        self.assertEqual(s, "phi*r + 2*phi*z + z")

    def testEvaluateWithScalarFunction(self):
        f, _ = mms.evaluate("diff(h*u, t)", "cos(x*t)", functions=["h"])
        s = mms.fparser(f)

        self.assertEqual(
            s,
            "-x*h(R.x, R.y, R.z, t)*sin(x*t) + "
            "cos(x*t)*Derivative(h(R.x, R.y, R.z, t), t)",
        )

    def testEvaluateWithVectorFunction(self):
        f, _ = mms.evaluate("div(h*u)", "cos(x*t)", vectorfunctions=["h"])
        s = mms.fparser(f)

        self.assertEqual(
            s,
            "-t*h_x(R.x, R.y, R.z, t)*sin(x*t) + "
            "cos(x*t)*Derivative(h_x(R.x, R.y, R.z, t), R.x) + "
            "cos(x*t)*Derivative(h_y(R.x, R.y, R.z, t), R.y) + "
            "cos(x*t)*Derivative(h_z(R.x, R.y, R.z, t), R.z)",
        )

    def testEvaluateWithKwargs(self):
        f, _ = mms.evaluate("div(h*u)", "cos(x*t)*e_i", scalars=["k"], h="k*x*x")
        s = mms.fparser(f)

        self.assertEqual(s, "-x^2*k*t*sin(x*t) + 2*x*k*cos(x*t)")

    def testEvaluateVectorFunction(self):
        f, e = mms.evaluate("div(u.outer(u))", "cos(x*t)*e_i")

        s = mms.fparser(f)
        self.assertEqual(s, "[-2*t*sin(x*t)*cos(x*t), 0, 0]")

        s = mms.fparser(e)
        self.assertEqual(s, "[cos(x*t), 0, 0]")

    def testExceptions(self):

        try:
            mms.evaluate("div(h*u)", "cos(x*t)*e_i", scalars=["R"], h="k*x*x")
        except SyntaxError as e:
            self.assertIn("name 'R'", str(e))

        try:
            mms.evaluate("div(h*u)", "cos(x*t)*e_i", scalars=["x"], h="k*x*x")
        except SyntaxError as e:
            self.assertIn("name 'x'", str(e))

        try:
            mms.evaluate("div(h*u)", "cos(x*t)*e_i", scalars=["t"], h="k*x*x")
        except SyntaxError as e:
            self.assertIn("name 't'", str(e))

        try:
            mms.evaluate("div(h*u)", "cos(x*t)*e_i", scalars=["e_k"], h="k*x*x")
        except SyntaxError as e:
            self.assertIn("name 'e_k'", str(e))

    def testHit(self):
        f, s = mms.evaluate("a*div(k*grad(u))", "x**3", scalars=["k", "a"])
        n = mms.build_hit(f, "force", a=42).render()

        self.assertIn("[force]", n)
        self.assertIn("type = ParsedFunction", n)
        self.assertIn("expression = '6*x*a*k'", n)
        self.assertIn("symbol_names = 'a k'", n)
        self.assertIn("symbol_values = '42 1.0'", n)


class TestFParserPrinter(unittest.TestCase):

    def testRelationalConditions(self):
        x, y = Symbol("x"), Symbol("y")

        # Powers and functions inside conditions must use FParser syntax
        self.assertEqual(
            mms.fparser(Piecewise((1, x**2 <= 0.5), (x**2, True))),
            "if(x^2 <= 0.5,1,x^2)",
        )
        self.assertEqual(
            mms.fparser(Piecewise((1, Abs(x**2 - 1) < 0.5), (0, True))),
            "if(abs(x^2 - 1) < 0.5,1,0)",
        )

        # FParser compares equality with a single '=' and inequality with '!='
        self.assertEqual(
            mms.fparser(Piecewise((1, Eq(x**2, 2)), (x, True))),
            "if(x^2 = 2,1,x)",
        )
        self.assertEqual(
            mms.fparser(Piecewise((1, Ne(x**2, 2)), (x, True))),
            "if(x^2 != 2,1,x)",
        )

        # Compound boolean combinations and lower-precedence operands
        self.assertEqual(
            mms.fparser(And(x**2 >= 1, y**3 < 8)),
            "x^2 >= 1 & y^3 < 8",
        )
        self.assertEqual(
            mms.fparser(Or(Eq(x**2, 1), Ne(y, 2))),
            "x^2 = 1 | y != 2",
        )
        self.assertEqual(
            mms.fparser(Not(And(x**2 < 1, y**3 < 8))),
            "!(x^2 < 1 & y^3 < 8)",
        )
        self.assertEqual(
            mms.fparser(Eq(x < 1, y < 1)),
            "(x < 1) = (y < 1)",
        )

        # Relational nodes are handled directly (not recorded as unsupported)
        _, not_supported, code = mms.FParserPrinter().doprint(Eq(x**2, 2))
        self.assertEqual(not_supported, set())
        self.assertEqual(code, "x^2 = 2")
        self.assertEqual(mms.fparser(sin(x), assign_to="s"), "s = sin(x);")


if __name__ == "__main__":
    unittest.main(module=__name__, verbosity=2)
