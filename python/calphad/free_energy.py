#!/usr/bin/env python3
# This file is part of the MOOSE framework
# https://mooseframework.inl.gov
#
# All rights reserved, see COPYRIGHT for full restrictions
# https://github.com/idaholab/moose/blob/master/COPYRIGHT
#
# Licensed under LGPL 2.1, please see LICENSE for details
# https://www.gnu.org/licenses/lgpl-2.1.html

"""
free_energy.py exports free energy expressions from a TDB thermodynamic databse
to the MOOSE input file format.

Usage:
  free_energy.py database.tdb [list of phases]

If no list of phases is supplied all phases are exported.
"""

import os
import re
import sys

_MMS_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "mms")
if _MMS_DIR not in sys.path:
    sys.path.append(_MMS_DIR)

from fparser import fparser


def sanitize_identifier(raw):
    """Replace every character FParser does not accept in an identifier with '_'."""
    return re.sub(r"[^0-9A-Za-z_]", "_", raw)


def site_fraction_name(phase_name, sublattice_index, species_name):
    """Build an FParser-valid identifier for a pycalphad site fraction."""
    name = sanitize_identifier("%s_%s%s" % (phase_name, sublattice_index, species_name))
    if not name or name[0].isdigit():
        name = "Y_" + name
    return name


def rename_variables(ast, variables, site_fraction_cls=None, symbol_cls=None):
    """Replace SiteFraction symbols with FParser-valid variable names.

    Returns ``(replaced_ast, variable_names)`` preserving ``variables`` order.
    """
    if site_fraction_cls is None:
        from pycalphad.variables import SiteFraction

        site_fraction_cls = SiteFraction

    if symbol_cls is None:
        from symengine import Symbol

        symbol_cls = Symbol

    # pycalphad names site fractions Y(PHASE,SUBLATTICE,SPECIES), which is not
    # a valid FParser variable name
    used = {str(v) for v in variables if not isinstance(v, site_fraction_cls)}
    names = {}
    for v in variables:
        if isinstance(v, site_fraction_cls):
            base = site_fraction_name(
                v.phase_name, v.sublattice_index, v.species.escaped_name
            )
            candidate = base
            suffix = 1
            while candidate in used:
                candidate = "%s_%d" % (base, suffix)
                suffix += 1
            used.add(candidate)
            names[v] = symbol_cls(candidate)

    replaced_ast = ast.xreplace(names) if names else ast
    var_names = [str(names.get(v, v)) for v in variables]
    return replaced_ast, var_names


def format_material_block(phase, expression, variables):
    """Format a MOOSE DerivativeParsedMaterial input block for a phase.

    The phase name is sanitized because the exported property name is referenced from
    FParser expressions in downstream materials, where it becomes a variable name in
    the parsed expression. A character such as '-' would parse as an operator there.
    """
    name = "F_" + sanitize_identifier(phase)
    lines = [
        "  [%s]" % name,
        "    type = DerivativeParsedMaterial",
        "    property_name = %s" % name,
        "    expression = '%s'" % expression,
        "    coupled_variables = '%s'" % " ".join(variables),
        "  []",
    ]
    return "\n".join(lines)


def export_phase(db, phase):
    """Export a single CALPHAD phase from ``db`` as a MOOSE input block."""
    from pycalphad import Model

    # get constituents
    constituents = list(set([i for c in db.phases[phase].constituents for i in c]))

    # create thermodynamic model
    m = Model(db, constituents, phase)

    # export fparser expression and coupled variables
    replaced_ast, var_names = rename_variables(m.ast, m.variables)
    return format_material_block(phase, fparser(replaced_ast), var_names)


def main(argv=None):
    """CLI entry point for exporting CALPHAD free energies."""
    if argv is None:
        argv = sys.argv

    # get commandline arguments
    if len(argv) < 2:
        print("usage:\n\t%s database.tdb [list of phases]\n" % argv[0])
        print(
            "Generate MOOSE input blocks for free energies from a supplied thermodynamic"
        )
        print("database (.tdb) file. Further documentation can be found at")
        print("moose/python/doc/content/python/CALPHAD_free_energies.md")
        return 1

    from pycalphad import Database

    db_filename = argv[1]
    phases = argv[2:]

    # open the thermodynamic database file
    try:
        db = Database(db_filename)
    except OSError as e:
        print("Error opening database file.")
        print(e)
        return 1

    # compile list of phases to extract
    available_phases = list(db.phases)
    if len(phases) == 0:
        phases = available_phases
    else:
        # check that the user specified phases provided in the input file
        if not set(phases) <= set(available_phases):
            print("The available phases are:")
            print(available_phases)
            return 1

    for phase in phases:
        print(export_phase(db, phase))

    return 0


if __name__ == "__main__":
    sys.exit(main())
