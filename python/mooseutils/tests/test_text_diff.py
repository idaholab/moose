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
import mooseutils


class TestTextDiff(unittest.TestCase):
    def testStringDiff(self):
        msg = mooseutils.text_diff("a\nb", "a\nc")
        self.assertIsInstance(msg, str)
        self.assertNotIn("b'", msg)
        self.assertEqual(
            msg,
            "\nThe supplied text differs from the gold as follows:\n"
            "~~~~\n"
            "  a\n\n"
            "- c\n"
            "+ b\n"
            "~~~~",
        )

    def testListDiff(self):
        msg = mooseutils.text_diff(["a", "b"], ["a", "c"])
        self.assertEqual(
            msg,
            "\nThe supplied text differs from the gold as follows:\n"
            "~~~\n"
            "  a\n"
            "- c\n"
            "+ b\n"
            "~~~",
        )

    def testUnicodeDiff(self):
        msg = mooseutils.text_diff("alpha\nbeta \u03b2\n", "alpha\ngamma \u03b3\n")
        self.assertNotIn("b'", msg)
        self.assertIn("- gamma \u03b3\n", msg)
        self.assertIn("+ beta \u03b2\n", msg)

    def testIdenticalInputs(self):
        msg = mooseutils.text_diff("same\nline\n", "same\nline\n")
        self.assertIn("  same\n", msg)
        self.assertIn("  line\n", msg)
        self.assertNotIn("\n- ", msg)
        self.assertNotIn("\n+ ", msg)

    def testEmptyInputs(self):
        expected = "\nThe supplied text differs from the gold as follows:\n\n\n"
        self.assertEqual(mooseutils.text_diff("", ""), expected)
        self.assertEqual(mooseutils.text_diff([], []), expected)

        added = mooseutils.text_diff("a\n", "")
        self.assertIn("+ a\n", added)
        self.assertNotIn("b'", added)

        removed = mooseutils.text_diff("", "a\n")
        self.assertIn("- a\n", removed)
        self.assertNotIn("b'", removed)

    def testMixedStringAndList(self):
        msg = mooseutils.text_diff("a\nb", ["a\n", "c"])
        self.assertEqual(
            msg,
            "\nThe supplied text differs from the gold as follows:\n"
            "~~~~\n"
            "  a\n\n"
            "- c\n"
            "+ b\n"
            "~~~~",
        )

    def testRuleWidthMatchesLongestLine(self):
        msg = mooseutils.text_diff(["short", "much longer line"], ["short", "other"])
        lines = msg.splitlines()
        # Longest ndiff line is "+ much longer line" (18 characters).
        self.assertEqual(lines[2], "~" * 18)
        self.assertEqual(lines[-1], "~" * 18)


if __name__ == "__main__":
    unittest.main(module=__name__, verbosity=2, buffer=True)
