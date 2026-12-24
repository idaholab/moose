import mooseutils
import numpy
import os
import pandas
import unittest


class TestGeostrophicSphere(unittest.TestCase):
    """L1 convergence to a steady geostrophic flow on a rotating sphere."""

    def testUpwind(self):
        executable = os.environ.get("MOOSE_PYTHONUNITTEST_EXECUTABLE")
        if executable is None:
            executable = mooseutils.find_moose_executable_recursive(os.getcwd())

        # Uniform refinement would not move the new nodes onto the sphere, so the mesh is refined
        # through the number of bisections of the icosahedron.
        rows = []
        for depth in [2, 3, 4]:
            file_base = f"geostrophic_sphere_{depth}"
            mooseutils.run_executable(
                executable,
                "-i",
                "geostrophic_sphere.i",
                f"depth={depth}",
                f"Outputs/file_base={file_base}",
                suppress_output=True,
            )
            rows.append(pandas.read_csv(f"{file_base}.csv").iloc[-1])
        df = pandas.DataFrame(rows)

        # The first-order scheme converges at a rate that approaches one from below; the measured
        # rates are 0.93 for the depth and both momentum errors, with a depth error of 0.142 on
        # the finest mesh of 5120 cells.
        for pp in ["l1_h", "l1_hu", "l1_hw"]:
            rate = numpy.polyfit(numpy.log(df["dx"]), numpy.log(df[pp]), 1)[0]
            print(f"{pp}: errors {list(df[pp])}, rate {rate:.3f}")
            self.assertGreater(rate, 0.85)
            self.assertLess(rate, 1.05)
        self.assertLess(df["l1_h"].iloc[-1], 0.15)


if __name__ == "__main__":
    unittest.main(__name__, verbosity=2)
