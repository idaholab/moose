# This file is part of the MOOSE framework
# https://mooseframework.inl.gov
#
# All rights reserved, see COPYRIGHT for full restrictions
# https://github.com/idaholab/moose/blob/master/COPYRIGHT
#
# Licensed under LGPL 2.1, please see LICENSE for details
# https://www.gnu.org/licenses/lgpl-2.1.html

from TestHarnessTestCase import TestHarnessTestCase


class TestHarnessTester(TestHarnessTestCase):
    def getSpecs(self, harness, name):
        return self.getJobWithName(harness, name).getTester().specs

    def testGlobalCapabilitiesPropagated(self):
        # The capability set on the parent block reaches the child, where "foo" is unknown
        result = self.runTests(
            "-i", "global_capabilities", minimal_capabilities=True, exit_code=132
        )
        assert result.harness is not None
        test = self.getJobWithName(result.harness, "always_ok")
        self.assertEqual(test.getTester().getStatusMessage(), "UNKNOWN CAPABILITIES")
        self.assertIn(
            "The following capabilities are unknown: foo", test.getTester().getOutput()
        )

    def testGlobalPrereqPropagated(self):
        # The prereq of the parent block reaches both tests below it. The name of a test
        # includes its parent block, so "pre" names no test and both tests fail.
        result = self.runTests("-i", "global_prereq", "--dry-run", exit_code=132)
        for name in ["pre", "child"]:
            self.assertRegex(
                result.output,
                rf"test_harness\.parent/{name}.*FAILED \(unknown dependency pre\)",
            )

    def testInheritedValues(self):
        result = self.runTests("-i", "parameter_propagation", "--dry-run")
        harness = result.harness
        assert harness is not None

        # A test takes the value of the [Tests] block
        self.assertEqual(self.getSpecs(harness, "inherits")["max_time"], 100)
        # The value of a test replaces the inherited value
        self.assertEqual(self.getSpecs(harness, "overrides")["max_time"], 200)

        # The value of a group replaces the value of the [Tests] block, and a group
        # can supply a required parameter
        specs = self.getSpecs(harness, "group/required_from_group")
        self.assertEqual(specs["max_time"], 300)
        self.assertEqual(specs["command"], "true")

        # An inherited list is split in the same way as the list of a test
        self.assertEqual(
            self.getSpecs(harness, "ordered/after")["prereq"], ["inherits", "overrides"]
        )
