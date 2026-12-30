# This file is part of the MOOSE framework
# https://mooseframework.inl.gov
#
# All rights reserved, see COPYRIGHT for full restrictions
# https://github.com/idaholab/moose/blob/master/COPYRIGHT
#
# Licensed under LGPL 2.1, please see LICENSE for details
# https://www.gnu.org/licenses/lgpl-2.1.html

import unittest

from mooseutils import apply_template_arguments
from mooseutils.MooseException import MooseException


class TestTemplateArguments(unittest.TestCase):
    def testReplacesDefinedArguments(self):
        content = "Hello {{name}} from {{app}}!"
        self.assertEqual(
            apply_template_arguments(content, name="MOOSE", app="mastodon"),
            "Hello MOOSE from mastodon!",
        )

    def testUndefinedArgumentRaises(self):
        content = "Hello {{nmae}}!"
        message = "The template argument 'nmae' was not defined"
        with self.assertRaisesRegex(MooseException, message):
            apply_template_arguments(content, name="MOOSE")


if __name__ == "__main__":
    unittest.main()
