# This file is part of the MOOSE framework
# https://mooseframework.inl.gov
#
# All rights reserved, see COPYRIGHT for full restrictions
# https://github.com/idaholab/moose/blob/master/COPYRIGHT
#
# Licensed under LGPL 2.1, please see LICENSE for details
# https://www.gnu.org/licenses/lgpl-2.1.html

"""Level set convergence rates on QUAD4 and QUAD9, with and without SUPG."""

import os
import unittest

import mms
from mooseutils import fuzzyAbsoluteEqual

LEVELS = 4  # uniform_refine 0 to 3, from the 4 by 4 mesh to 32 by 32
SECOND = ["Mesh/second_order=true", "Variables/phi/order=SECOND"]
SUPG = ["Kernels/active='time advection time_supg advection_supg'"]
FIGURE = os.path.join(
    os.path.dirname(os.path.abspath(__file__)),
    "../../doc/content/media/level_set/example_convergence.png",
)


def run_spatial(*args):
    """Run convergence.i on each mesh of the study, with ARGS on the command line."""
    # The executable is the level set module directory, which holds level_set-opt
    return mms.run_spatial(
        "convergence.i",
        LEVELS,
        *args,
        console=False,
        executable=os.path.join(os.path.dirname(os.path.abspath(__file__)), "../.."),
    )


def fit(df, label):
    """Fit the convergence rate of the errors in DF, labelled LABEL."""
    fig = mms.ConvergencePlot(xlabel="Element size, $h$", ylabel="$L_2$ error")
    fig.plot(
        df,
        label=[label],
        marker="o",
        markersize=8,
        num_fitted_points=3,
        slope_precision=2,
    )
    return fig


class TestPlainFirst(unittest.TestCase):
    """The convergence rate on first-order elements."""

    def test(self):
        """Check the fitted rate."""
        fig = fit(run_spatial(), "QUAD4")
        # Pre-asymptotic on these meshes: the fit gives 2.1, not 2
        self.assertTrue(fuzzyAbsoluteEqual(fig.label_to_slope["QUAD4"], 2.1, 0.1))


class TestPlainSecond(unittest.TestCase):
    """The convergence rate on second-order elements."""

    def test(self):
        """Check the fitted rate."""
        fig = fit(run_spatial(*SECOND), "QUAD9")
        self.assertTrue(fuzzyAbsoluteEqual(fig.label_to_slope["QUAD9"], 3.0, 0.1))


class TestSUPGFirst(unittest.TestCase):
    """The convergence rate on first-order elements with SUPG."""

    def test(self):
        """Check the fitted rate."""
        fig = fit(run_spatial(*SUPG), "QUAD4, SUPG")
        self.assertTrue(fuzzyAbsoluteEqual(fig.label_to_slope["QUAD4, SUPG"], 2.3, 0.1))


class TestSUPGSecond(unittest.TestCase):
    """The convergence rate on second-order elements with SUPG."""

    def test(self):
        """Check the fitted rate."""
        fig = fit(run_spatial(*SECOND, *SUPG), "QUAD9, SUPG")
        self.assertTrue(fuzzyAbsoluteEqual(fig.label_to_slope["QUAD9, SUPG"], 3.0, 0.1))


def plot():
    """Draw the four cases on one figure for the documentation."""
    fig = mms.ConvergencePlot(xlabel="Element size, $h$", ylabel="$L_2$ error")
    cases = {
        "QUAD4": [],
        "QUAD9": SECOND,
        "QUAD4, SUPG": SUPG,
        "QUAD9, SUPG": SECOND + SUPG,
    }
    for label, args in cases.items():
        df = run_spatial(*args)
        fig.plot(
            df,
            label=label,
            marker="o",
            markersize=8,
            num_fitted_points=3,
            slope_precision=2,
        )
        print("%s, %f" % (label, fig.label_to_slope[label]))
    fig.save(FIGURE)


if __name__ == "__main__":
    plot()
