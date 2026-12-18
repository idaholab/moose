#!/usr/bin/python
# This file is part of the MOOSE framework
# https://mooseframework.inl.gov
#
# All rights reserved, see COPYRIGHT for full restrictions
# https://github.com/idaholab/moose/blob/master/COPYRIGHT
#
# Licensed under LGPL 2.1, please see LICENSE for details
# https://www.gnu.org/licenses/lgpl-2.1.html

import os, re, time
import moosetree
import pyhit

"""
Parser object for reading HIT formatted files
"""


class Parser:

    @staticmethod
    def checkDuplicates(root):
        """Check for duplicate blocks and/or parameters"""
        paths = set()

        for node in moosetree.iterate(root, method=moosetree.IterMethod.PRE_ORDER):
            if node.fullpath in paths:
                yield ('duplicate section "{}"'.format(node.fullpath), node)
            else:
                paths.add(node.fullpath)

            for key, _ in node.params():
                fullparam = os.path.join(node.fullpath, key)
                if fullparam in paths:
                    yield ('duplicate parameter "{}"'.format(fullparam), node, key)
                else:
                    paths.add(fullparam)

    def __init__(self, factory, warehouse, check_for_type=True):
        self.factory = factory
        self.warehouse = warehouse
        self._check_for_type = check_for_type
        self.root = None
        self.errors = []
        self.fname = ""

    def parse(self, filename, default_values=None):

        self.fname = os.path.abspath(filename)

        try:
            root = pyhit.load(self.fname)
        except Exception as err:
            # Syntax errors from pyhit come with file context
            self.errors.extend(str(err).splitlines())
            return
        self.root = root(0)  # make the [Tests] block the root

        self.check()
        self._parseNode(filename, self.root, default_values, {})

    def check(self):
        """Perform error checking on the loaded hit tree"""
        for err in Parser.checkDuplicates(self.root):
            self.error(*err)

    def error(self, msg, node=None, param=None):
        if node is not None:
            line = node.line(param) if param else node.line()
            self.errors.append("{}:{}: {}".format(self.fname, line, msg))
        else:
            self.errors.append("{}: {}".format(self.fname, msg))

    def extractParams(self, params, getpot_node, inherited=None):
        # State that is kept within the parameters so that we
        # can call this multiple times as we add in more parameters
        if not params.isValid("_have_parse_errors"):
            params.addPrivateParam("_have_parse_errors", False)
        if not params.isValid("_params_parsed"):
            params.addPrivateParam("_params_parsed", set())
        params_parsed = params["_params_parsed"]

        # Populate all of the parameters of this test node
        # using the GetPotParser.  We'll loop over the parsed node
        # so that we can keep track of ignored parameters as well
        have_err = False

        # The parameters of the blocks above this node come first, so that the
        # parameters of the node replace them
        values = dict(inherited) if inherited else {}
        values.update(getpot_node.params())

        for key, value in values.items():
            param_path = os.path.join(getpot_node.fullpath, key)

            # Parameter has already been parsed in the past; used
            # when calling this multiple times
            if param_path in params_parsed:
                continue
            params_parsed.add(key)

            # Parameter is unused
            if key not in params:
                continue

            if params.type(key) == list:
                if isinstance(value, str):
                    value = value.replace("\n", " ")
                    params.setParamByUser(key, re.split(r"\s+", value))
                else:
                    params.setParamByUser(key, [str(value)])
            else:
                if isinstance(value, str) and re.match('".*"', value):  # Strip quotes
                    params.setParamByUser(key, value[1:-1])
                else:
                    if key in params.strict_types:
                        # The developer wants to enforce a specific type without setting a valid value
                        strict_type = params.strict_types[key]

                        if strict_type == time.struct_time:
                            # Dates have to be parsed
                            try:
                                params.setParamByUser(
                                    key, time.strptime(value, "%m/%d/%Y")
                                )
                            except ValueError:
                                self.error(
                                    "invalid date value: '{}=\"{}\"'".format(
                                        child.fullpath, value
                                    ),
                                    node=child,
                                )
                                have_err = True
                        elif strict_type != type(value):
                            self.error(
                                "wrong data type for parameter value: '{}=\"{}\"'".format(
                                    child.fullpath, value
                                ),
                                node=child,
                            )
                            have_err = True
                    else:
                        # Otherwise, just do normal assignment
                        params.setParamByUser(key, value)

        if have_err:
            params["_have_parse_errors"] = True

    def checkParams(self, params, node):
        # Check for unused parameters
        for key, _ in node.params():
            if key not in params:
                self.error(f'unused parameter "{key}"', node=node, param=key)

        # Check for missing required parameters
        params_parsed = params["_params_parsed"]
        missing = params.required_keys() - params_parsed
        if len(missing) > 0:
            self.error("missing required parameter(s): " + ", ".join(missing))
            params["_have_parse_errors"] = True

    # private:
    def _parseNode(self, filename, node, default_values, inherited):

        if "type" in node:
            moose_type = node["type"]

            # Get the valid Params for this type
            params = self.factory.validParams(moose_type)

            # Record full path of node
            params.addParam("hit_path", node.fullpath, "HIT path to test in spec file")

            # Apply any new defaults
            for key, value in default_values.params():
                if key in params.keys():
                    if key == "cli_args":
                        params[key].append(value)
                    else:
                        params[key] = value
                elif key == "allow_override":
                    print(
                        f'WARNING: {default_values.filename()}:{default_values.line(key)}: unused parameter "{key}"'
                    )

            # Extract the parameters from the hit node and from the blocks above it
            self.extractParams(params, node, inherited)

            # Add factory and warehouse as private params of the object
            params.addPrivateParam("_factory", self.factory)
            params.addPrivateParam("_warehouse", self.warehouse)
            params.addPrivateParam("_parser", self)
            params.addPrivateParam("_root", self.root)
            params.addPrivateParam("_node", node)

            # Build the object
            try:
                # Augment the parameters if needed. This allows an object
                # to add additional parameters depending on its own parameters
                # that have just been parsed
                params = self.factory.augmentParams(moose_type, params)

                # Extract any new parameters that may have been added
                # from augmentParams()
                self.extractParams(params, node, inherited)

                # Check for unused parameters and parameter parse errors
                self.checkParams(params, node)

                # Build the object
                moose_object = self.factory.create(moose_type, node.name, params)

                # Put it in the warehouse
                self.warehouse.addObject(moose_object)
            except Exception as e:
                e_split = str(e).splitlines()
                messages = [f"Failed to create Tester: {e_split[0]}"]
                if len(e_split) > 1:
                    messages += [f"  {v}" for v in e_split[1:]]
                for message in messages:
                    self.error(message, node=node)

        # Are we in a tree node that "looks" like it should contain a buildable object?
        elif (
            node.parent.fullpath == "Tests"
            and self._check_for_type
            and not self._looksLikeValidSubBlock(node)
        ):
            self.error(
                'missing "type" parameter in block "{}"'.format(node.fullpath),
                node=node,
            )

        # The parameters of a block that is not a test are defaults for the tests
        # below it. A block replaces a value that it inherits.
        if "type" not in node:
            inherited = dict(inherited)
            inherited.update(node.params())

        # Loop over the section names and parse them
        for child in node:
            self._parseNode(filename, child, default_values, inherited)

    # This routine returns a Boolean indicating whether a given block
    # looks like a valid subblock. In the Testing system, a valid subblock
    # has a "type" and no children blocks.
    def _looksLikeValidSubBlock(self, node):
        return "type" in node and len(node) == 0
