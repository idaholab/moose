#!/usr/bin/env python3
"""Check that exodiff reports a difference it is supposed to catch.

The polyhedron comparisons in exodiff are only exercised by a test that fails: a test comparing a
file against an identical copy passes just as well when the comparison comes back vacuous, which is
what it did before NFACED blocks were understood. This builds a mesh that differs from a gold file
in one respect, runs exodiff against that gold, and requires both a non-zero exit status and the
diagnostic naming the difference.

Usage: exodiff_detects.py <expected diagnostic> <input> <gold> [mesh overrides ...]
"""

import os
import shutil
import subprocess
import sys

if len(sys.argv) < 4:
    print(__doc__)
    sys.exit(1)

expected, input_file, gold_file = sys.argv[1:4]
overrides = sys.argv[4:]

CWD = os.path.dirname(os.path.realpath(__file__))
MOOSE_DIR = os.getenv("MOOSE_DIR", os.path.abspath(os.path.join(CWD, "..", "..", "..")))


def locate(name, *in_place):
    """Find a MOOSE executable, whether built in place, installed, or on PATH."""
    candidate = os.path.join(MOOSE_DIR, *in_place)
    if os.path.exists(candidate):
        return candidate
    candidate = shutil.which(name)
    if candidate is None:
        print(f"Failed to locate the {name} executable.")
        sys.exit(1)
    return candidate


exodiff = locate("exodiff", "framework", "contrib", "exodiff", "exodiff")

# Whichever moose_test method is built; the mesh this writes is method independent.
app = None
for method in ("opt", "devel", "dbg", "oprof"):
    candidate = os.path.join(MOOSE_DIR, "test", f"moose_test-{method}")
    if os.path.exists(candidate):
        app = candidate
        break
if app is None:
    print("Failed to locate the moose_test executable.")
    sys.exit(1)

# Name the mesh after the gold it is compared against and the expected diagnostic, so that
# concurrently running cases of this script do not write the same file.
tag = "".join(
    c if c.isalnum() else "_" for c in f"{os.path.basename(gold_file)}_{expected}"
)
perturbed = os.path.join(CWD, f"exodiff_detects_{tag[:60]}_in.e")
mesh = [app, "-i", os.path.join(CWD, input_file), "--mesh-only", perturbed] + overrides
print("Running:", " ".join(mesh))
if subprocess.run(mesh, stdout=subprocess.DEVNULL).returncode != 0:
    print("Failed to generate the perturbed mesh.")
    sys.exit(1)

try:
    # -pedantic compares the mesh in file order; without it exodiff matches elements by location,
    # which is a different code path and can reorder away the difference under test.
    command = [exodiff, "-pedantic", perturbed, os.path.join(CWD, gold_file)]
    print("Running:", " ".join(command))
    result = subprocess.run(command, capture_output=True, text=True)
    output = result.stdout + result.stderr
    print(output)

    if result.returncode == 0:
        print(
            f"FAILED: exodiff reported no difference, but should have reported: {expected}"
        )
        sys.exit(1)
    if expected not in output:
        print(
            f"FAILED: exodiff reported a difference, but not the expected one: {expected}"
        )
        sys.exit(1)

    print(f"Passed: exodiff reported {expected}")
finally:
    if os.path.exists(perturbed):
        os.remove(perturbed)
