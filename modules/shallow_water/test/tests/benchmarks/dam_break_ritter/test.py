import mms
import numpy
import unittest


def run_spatial(*args, **kwargs):
    try:
        kwargs["executable"] = "../../../../"
        return mms.run_spatial(*args, **kwargs)
    except Exception:
        kwargs["executable"] = "../../../../../combined/"
        return mms.run_spatial(*args, **kwargs)


class TestRitterDamBreakFV(unittest.TestCase):
    """L1 convergence of the finite volume discretization to the exact dry-bed dam break solution."""

    def check(self, limiter, rate_min, rate_max, l1_h_max):
        df = run_spatial(
            "ritter_fv.i",
            4,
            f"limiter={limiter}",
            x_pp="dx",
            y_pp=["l1_h", "l1_hu"],
            file_base=f"ritter_fv_{limiter}_{{0}}",
            console=False,
        )
        for pp in ["l1_h", "l1_hu"]:
            rate = numpy.polyfit(numpy.log(df["dx"]), numpy.log(df[pp]), 1)[0]
            print(f"{limiter} {pp}: errors {list(df[pp])}, rate {rate:.3f}")
            self.assertGreater(rate, rate_min)
            self.assertLess(rate, rate_max)
        self.assertLess(df["l1_h"].iloc[-1], l1_h_max)

    def testUpwind(self):
        # The first-order scheme smears the rarefaction corner and the wet-dry front; the measured
        # rates are 0.56 (h) and 0.57 (hu), with an error of 4.6e-3 in h on the finest mesh of
        # 400 cells.
        self.check("upwind", 0.5, 0.65, 5e-3)

    def testVenkatakrishnan(self):
        # The kink at the head of the rarefaction and the wet-dry front, where the reconstruction
        # falls back to the cell values, limit the L1 rate to about one; the measured rates are
        # 1.04 (h) and 1.06 (hu), with an error of 7.4e-4 in h on the finest mesh of 400 cells.
        self.check("venkatakrishnan", 0.9, 1.2, 8.5e-4)


if __name__ == "__main__":
    unittest.main(__name__, verbosity=2)
