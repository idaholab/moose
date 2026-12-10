import mms
import unittest
from mooseutils import fuzzyAbsoluteEqual


def run_spatial(*args, **kwargs):
    try:
        kwargs["executable"] = "../../../../../../../"
        return mms.run_spatial(*args, **kwargs)
    except:
        kwargs["executable"] = "../../../../../../../../combined/"
        return mms.run_spatial(*args, **kwargs)


class TestCGDGP1P1(unittest.TestCase):
    def test(self):
        primal_labels = ["L2u", "L2v", "L2T"]
        pressure_labels = ["L2p"]
        labels = primal_labels + pressure_labels
        df1 = run_spatial(
            "hybrid-cg-dg-mms.i",
            3,
            "Mesh/gen/nx=10",
            "Mesh/gen/ny=10",
            y_pp=labels,
            mpi=4,
        )
        fig = mms.ConvergencePlot(xlabel="Element Size ($h$)", ylabel="$L_2$ Error")
        fig.plot(
            df1,
            label=labels,
            marker="o",
            markersize=8,
            num_fitted_points=3,
            slope_precision=1,
        )
        fig.save("cgdg-p1p1.png")
        for key, value in fig.label_to_slope.items():
            print("%s, %f" % (key, value))
            if key in primal_labels:
                self.assertTrue(fuzzyAbsoluteEqual(value, 2.0, 0.1))
            else:
                self.assertTrue(fuzzyAbsoluteEqual(value, 1.0, 0.1))


class TestCGDGP2P1(unittest.TestCase):
    def test(self):
        primal_labels = ["L2u", "L2v", "L2T"]
        pressure_labels = ["L2p"]
        labels = primal_labels + pressure_labels
        df1 = run_spatial(
            "hybrid-cg-dg-mms.i",
            3,
            "Variables/u/order=SECOND",
            "Variables/v/order=SECOND",
            "Variables/T/order=SECOND",
            "Mesh/gen/nx=16",
            "Mesh/gen/ny=16",
            y_pp=labels,
            mpi=8,
        )
        fig = mms.ConvergencePlot(xlabel="Element Size ($h$)", ylabel="$L_2$ Error")
        fig.plot(
            df1,
            label=labels,
            marker="o",
            markersize=8,
            num_fitted_points=3,
            slope_precision=1,
        )
        fig.save("cgdg-p2p1.png")
        for key, value in fig.label_to_slope.items():
            print("%s, %f" % (key, value))
            if key in primal_labels:
                self.assertTrue(fuzzyAbsoluteEqual(value, 3.0, 0.1))
            else:
                self.assertTrue(fuzzyAbsoluteEqual(value, 2.0, 0.1))


class TestCGDGP2P1L2Lagrange(unittest.TestCase):
    def test(self):
        primal_labels = ["L2u", "L2v", "L2T"]
        pressure_labels = ["L2p"]
        labels = primal_labels + pressure_labels
        df1 = run_spatial(
            "hybrid-cg-dg-mms.i",
            3,
            "Variables/u/family=L2_LAGRANGE",
            "Variables/v/family=L2_LAGRANGE",
            "Variables/T/family=L2_LAGRANGE",
            "Variables/u/order=SECOND",
            "Variables/v/order=SECOND",
            "Variables/T/order=SECOND",
            "--error",
            "--error-deprecated",
            "Mesh/gen/nx=6",
            "Mesh/gen/ny=6",
            y_pp=labels,
            mpi=4,
        )
        fig = mms.ConvergencePlot(xlabel="Element Size ($h$)", ylabel="$L_2$ Error")
        fig.plot(
            df1,
            label=labels,
            marker="o",
            markersize=8,
            num_fitted_points=3,
            slope_precision=1,
        )
        fig.save("cgdg-p2p1-l2-lagrange.png")
        for key, value in fig.label_to_slope.items():
            print("%s, %f" % (key, value))
            if key in primal_labels:
                self.assertTrue(fuzzyAbsoluteEqual(value, 3.0, 0.1))
            else:
                self.assertTrue(fuzzyAbsoluteEqual(value, 2.0, 0.1))


class TestCGDGP2P1L2Hierarchic(unittest.TestCase):
    def test(self):
        primal_labels = ["L2u", "L2v", "L2T"]
        pressure_labels = ["L2p"]
        labels = primal_labels + pressure_labels
        df1 = run_spatial(
            "hybrid-cg-dg-mms.i",
            3,
            "Variables/u/family=L2_HIERARCHIC",
            "Variables/v/family=L2_HIERARCHIC",
            "Variables/T/family=L2_HIERARCHIC",
            "Variables/u/order=SECOND",
            "Variables/v/order=SECOND",
            "Variables/T/order=SECOND",
            "--error",
            "--error-deprecated",
            "Mesh/gen/nx=6",
            "Mesh/gen/ny=6",
            y_pp=labels,
            mpi=4,
        )
        fig = mms.ConvergencePlot(xlabel="Element Size ($h$)", ylabel="$L_2$ Error")
        fig.plot(
            df1,
            label=labels,
            marker="o",
            markersize=8,
            num_fitted_points=3,
            slope_precision=1,
        )
        fig.save("cgdg-p2p1-l2-hierarchic.png")
        for key, value in fig.label_to_slope.items():
            print("%s, %f" % (key, value))
            if key in primal_labels:
                self.assertTrue(fuzzyAbsoluteEqual(value, 3.0, 0.1))
            else:
                self.assertTrue(fuzzyAbsoluteEqual(value, 2.0, 0.1))


if __name__ == "__main__":
    unittest.main(__name__, verbosity=2)
