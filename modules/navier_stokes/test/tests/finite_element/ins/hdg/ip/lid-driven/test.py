import mms
import unittest
from mooseutils import fuzzyAbsoluteEqual


class TestLid(unittest.TestCase):
    def test(self):
        df1 = mms.run_spatial(
            "mms-lid-driven.i",
            7,
            "--error",
            "--error-unused",
            y_pp=["L2u", "L2v", "L2p"],
            mpi=8,
        )

        fig = mms.ConvergencePlot(xlabel="Element Size ($h$)", ylabel="$L_2$ Error")
        fig.plot(
            df1,
            label=["L2u", "L2v", "L2p"],
            marker="o",
            markersize=8,
            num_fitted_points=3,
            slope_precision=1,
        )
        fig.save("lid.png")
        for key, value in fig.label_to_slope.items():
            print("%s, %f" % (key, value))
            if key == "L2p":
                self.assertTrue(fuzzyAbsoluteEqual(value, 1.0, 0.1))
            else:
                self.assertTrue(fuzzyAbsoluteEqual(value, 2.0, 0.1))


class TestLidSecond(unittest.TestCase):
    def test(self):
        df1 = mms.run_spatial(
            "mms-second-lid-driven.i",
            3,
            "Mesh/gen/nx=16",
            "Mesh/gen/ny=16",
            "--error",
            "--error-unused",
            y_pp=["L2u", "L2v", "L2p"],
            mpi=8,
        )

        fig = mms.ConvergencePlot(xlabel="Element Size ($h$)", ylabel="$L_2$ Error")
        fig.plot(
            df1,
            label=["L2u", "L2v", "L2p"],
            marker="o",
            markersize=8,
            num_fitted_points=3,
            slope_precision=1,
        )
        fig.save("second-lid.png")
        for key, value in fig.label_to_slope.items():
            print("%s, %f" % (key, value))
            if key == "L2p":
                self.assertTrue(fuzzyAbsoluteEqual(value, 2.0, 0.1))
            else:
                self.assertTrue(fuzzyAbsoluteEqual(value, 3.0, 0.1))


if __name__ == "__main__":
    unittest.main(__name__, verbosity=2)
