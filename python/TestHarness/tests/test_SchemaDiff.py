# This file is part of the MOOSE framework
# https://mooseframework.inl.gov
#
# All rights reserved, see COPYRIGHT for full restrictions
# https://github.com/idaholab/moose/blob/master/COPYRIGHT
#
# Licensed under LGPL 2.1, please see LICENSE for details
# https://www.gnu.org/licenses/lgpl-2.1.html

import os
import subprocess
import sys
import tempfile
import unittest

from TestHarnessTestCase import MOOSE_PYTHON, TestHarnessTestCase

TESTER_DIR = os.path.join(MOOSE_PYTHON, "TestHarness", "testers")
if TESTER_DIR not in sys.path:
    sys.path.append(TESTER_DIR)

from JSONDiff import JSONDiff
from SchemaDiff import SchemaDiff
from XMLDiff import XMLDiff


class TestHarnessTester(TestHarnessTestCase):
    def testSchemaDiff(self):
        output = self.runTests("-i", "schemadiff", exit_code=129).output
        self.assertRegex(
            output, r"test_harness\.schema_jsondiff.*?FAILED \(SCHEMADIFF\)"
        )
        self.assertRegex(
            output, r"test_harness\.schema_xmldiff.*?FAILED \(SCHEMADIFF\)"
        )
        self.assertRegex(
            output, r"test_harness\.schema_invalid_json.*?FAILED \(LOAD FAILED\)"
        )
        self.assertRegex(
            output, r"test_harness\.schema_invalid_xml.*?FAILED \(LOAD FAILED\)"
        )


class TestSchemaDiffStringLists(unittest.TestCase):
    """Test diffing of values stored as whitespace-separated strings."""

    def setUp(self):
        params = SchemaDiff.validParams()
        params["input"] = "input.i"
        # Private param normally set by Parser via Tester.augmentParams()
        params.addPrivateParam("_validation_classes", [])
        self.tester = SchemaDiff("test", params)

    def diff(self, gold, test):
        params = self.tester.specs
        return self.tester.do_deepdiff(
            {"value": gold}, {"value": test}, params["rel_err"], params["abs_zero"]
        )

    def testEqual(self):
        self.assertFalse(self.diff("-1 -2 3", "-1 -2 3"))
        self.assertFalse(self.diff("-1 -2 3", "-1 -2.000001 3"))
        self.assertFalse(self.diff("1e-11 -2", "-1e-11 -2"))

    def testNegativeValues(self):
        self.assertTrue(self.diff("-1 -2", "-1 -3"))
        self.assertTrue(self.diff("1 -2", "1 -2.5"))

    def testAbsZeroDoesNotSkipRemainingValues(self):
        self.assertTrue(self.diff("1e-11 1", "2e-11 2"))


class TestSchemaDiffIgnoredItems(unittest.TestCase):
    """Test exact key, value, and path exclusion for ignored_items."""

    def setUp(self):
        params = SchemaDiff.validParams()
        params["input"] = "input.i"
        params.addPrivateParam("_validation_classes", [])
        self.tester = SchemaDiff("test", params)

    def diff(self, gold, test, ignored_items):
        params = self.tester.specs
        return self.tester.do_deepdiff(
            gold, test, params["rel_err"], params["abs_zero"], ignored_items
        )

    def testExactKeyDoesNotMatchSubstring(self):
        gold = {"time": 1.0, "timestep_size": 0.5}
        test = {"time": 2.0, "timestep_size": 0.9}
        diff = self.diff(gold, test, ["time"])
        self.assertIn("timestep_size", diff)
        self.assertNotIn("root['time']", diff)

        same_other = {"time": 2.0, "timestep_size": 0.5}
        self.assertEqual(self.diff(gold, same_other, ["time"]), "")

    def testNestedAndListOfDictsKeys(self):
        gold = {
            "time_steps": [
                {"time": 1.0, "timestep_size": 0.5},
                {"time": 2.0, "timestep_size": 0.5},
            ],
            "removed_only": 1,
        }
        test = {
            "time_steps": [
                {"time": 9.0, "timestep_size": 0.5},
                {"time": 8.0, "timestep_size": 0.9},
            ],
            "added_only": 2,
        }
        diff = self.diff(gold, test, ["time", "removed_only", "added_only"])
        self.assertIn("timestep_size", diff)
        self.assertNotIn("removed_only", diff)
        self.assertNotIn("added_only", diff)
        self.assertNotIn("['time']", diff)

    def testKeyWithSpecialCharacters(self):
        for key in ["a'b", 'a"b', "a'b\"c", "a[0]", "root"]:
            gold = {key: 1, "keep": 1}
            test = {key: 2, "keep": 1}
            self.assertEqual(self.diff(gold, test, [key]), "")

            test_keep_diff = {key: 2, "keep": 3}
            self.assertIn("keep", self.diff(gold, test_keep_diff, [key]))

    def testExactValueIgnoredWithoutCrash(self):
        self.assertEqual(
            self.diff({"date": "2024-01-01"}, {"date": "2025-02-02"}, ["2024-01-01"]),
            "",
        )
        # Value appearing only in the test file should also be excluded
        self.assertEqual(
            self.diff({"date": "2025-02-02"}, {"date": "2024-01-01"}, ["2024-01-01"]),
            "",
        )
        # Substring inside another value must not be excluded
        diff = self.diff(
            {"msg": "updated on 2024-01-01"},
            {"msg": "updated on 2025-02-02"},
            ["2024-01-01"],
        )
        self.assertIn("root['msg']", diff)

    def testValueInsideListOnlySkipsMatchingElement(self):
        self.assertEqual(
            self.diff(
                {"items": ["skip", "keep"]},
                {"items": ["other", "keep"]},
                ["skip"],
            ),
            "",
        )
        diff = self.diff(
            {"items": ["skip", "keep"]},
            {"items": ["other", "changed"]},
            ["skip"],
        )
        self.assertIn("root['items'][1]", diff)
        self.assertNotIn("root['items'][0]", diff)

    def testBoolAndIntNotConfused(self):
        diff_bool = self.diff(
            {"flag": True, "count": 1},
            {"flag": False, "count": 1},
            [1],
        )
        self.assertIn("root['flag']", diff_bool)

        diff_int = self.diff(
            {"flag": True, "count": 1},
            {"flag": True, "count": 2},
            [True],
        )
        self.assertIn("root['count']", diff_int)

    def testRootPathEntries(self):
        # Exact dict path skips only that path, not sibling prefix matches
        diff = self.diff(
            {"a": {"b": 1, "b_extra": 2}},
            {"a": {"b": 9, "b_extra": 8}},
            ["root['a']['b']"],
        )
        self.assertIn("b_extra", diff)
        self.assertNotIn("root['a']['b']", diff)

        # Nested list-of-dicts path skips only the indexed element
        gold_ts = {
            "time_steps": [
                {"perf_graph_json": {"graph": {"a": 1}, "version": 1}},
                {"perf_graph_json": {"graph": {"a": 2}, "version": 1}},
            ]
        }
        test_ts = {
            "time_steps": [
                {"perf_graph_json": {"graph": {"a": 99}, "version": 1}},
                {"perf_graph_json": {"graph": {"a": 88}, "version": 1}},
            ]
        }
        diff_ts = self.diff(
            gold_ts,
            test_ts,
            ["root['time_steps'][0]['perf_graph_json']['graph']"],
        )
        self.assertIn("root['time_steps'][1]", diff_ts)
        self.assertNotIn("root['time_steps'][0]", diff_ts)

        # List-element path skips only the specified index
        diff_list = self.diff(
            {"items": [1, 2]},
            {"items": [9, 3]},
            ["root['items'][0]"],
        )
        self.assertIn("root['items'][1]", diff_list)
        self.assertNotIn("root['items'][0]", diff_list)

        # Double-quoted path is normalized to DeepDiff's canonical format
        self.assertEqual(
            self.diff(
                {"a": {"b": 1}},
                {"a": {"b": 2}},
                ['root["a"]["b"]'],
            ),
            "",
        )

        # Literal DeepDiff path for a key containing both quote types
        self.assertEqual(
            self.diff(
                {"a'b\"c": 1},
                {"a'b\"c": 2},
                ['root["a\'b"c"]'],
            ),
            "",
        )

    def testJSONDiffSystemInfoDoesNotHideSubstringKeys(self):
        params = JSONDiff.validParams()
        params["input"] = "input.i"
        params["jsondiff"] = ["out.json"]
        params["skip_keys"] = ["root['time_steps'][0]['perf_graph_json']['graph']"]
        params.addPrivateParam("_validation_classes", [])
        tester = JSONDiff("jtest", params)

        gold = {
            "app_name": "app_a",
            "multiapp_names": ["sub1"],
            "time_steps": [{"perf_graph_json": {"graph": {"t": 1.0}}}],
        }
        test = {
            "app_name": "app_b",
            "multiapp_names": ["sub2"],
            "time_steps": [{"perf_graph_json": {"graph": {"t": 9.0}}}],
        }
        diff = tester.do_deepdiff(
            gold,
            test,
            tester.specs["rel_err"],
            tester.specs["abs_zero"],
            tester.specs["ignored_items"],
        )
        self.assertIn("multiapp_names", diff)
        self.assertNotIn("root['app_name']", diff)
        self.assertNotIn("perf_graph_json", diff)

    def testXMLDiffWithRootPath(self):
        params = XMLDiff.validParams()
        params["input"] = "input.i"
        params["xmldiff"] = ["out.vtu"]
        params.addPrivateParam("_validation_classes", [])
        tester = XMLDiff("xtest", params)

        xml_template = (
            '<VTKFile type="UnstructuredGrid">'
            "<UnstructuredGrid><Piece><PointData>"
            '<DataArray Name="a">{a}</DataArray>'
            '<DataArray Name="b">{b}</DataArray>'
            "</PointData></Piece></UnstructuredGrid>"
            "</VTKFile>"
        )
        path = (
            "root['VTKFile']['UnstructuredGrid']['Piece']"
            "['PointData']['DataArray'][0]['#text']"
        )
        with tempfile.TemporaryDirectory() as tmpdir:
            gold_file = os.path.join(tmpdir, "gold.vtu")
            test_same = os.path.join(tmpdir, "same.vtu")
            test_diff = os.path.join(tmpdir, "diff.vtu")
            with open(gold_file, "w") as f:
                f.write(xml_template.format(a="1.0 2.0", b="3.0 4.0"))
            with open(test_same, "w") as f:
                f.write(xml_template.format(a="9.0 8.0", b="3.0 4.0"))
            with open(test_diff, "w") as f:
                f.write(xml_template.format(a="9.0 8.0", b="3.0 5.0"))

            gold_dict = tester.load_file(gold_file)
            same_dict = tester.load_file(test_same)
            diff_dict = tester.load_file(test_diff)

            self.assertEqual(
                tester.do_deepdiff(
                    gold_dict,
                    same_dict,
                    tester.specs["rel_err"],
                    tester.specs["abs_zero"],
                    [path],
                ),
                "",
            )
            diff = tester.do_deepdiff(
                gold_dict,
                diff_dict,
                tester.specs["rel_err"],
                tester.specs["abs_zero"],
                [path],
            )
            self.assertIn("DataArray'][1]['#text']", diff)
            self.assertNotIn("DataArray'][0]['#text']", diff)
