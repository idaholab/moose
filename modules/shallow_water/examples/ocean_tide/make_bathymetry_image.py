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
Converts the ETOPO1 global relief model to the 16 bit grayscale image read by ocean_tide.i.

The input is a NetCDF-3 file with the variable 'altitude' on a regular grid from -90 to 90
degrees latitude and -180 to 180 degrees longitude, both end points included, for example at 3
arc-minutes from the NOAA ERDDAP server:

  https://coastwatch.pfeg.noaa.gov/erddap/griddap/etopo180.nc?altitude[(-90):3:(90)][(-180):3:(180)]

Each pixel holds the mean elevation over its cell in meters plus OFFSET, with north at the top
and 180 degrees west at the left.
"""

import argparse

import numpy as np
from PIL import Image
from scipy.io import netcdf_file

# Added to the elevation in meters so that the deepest point on Earth (about -10930 m) is stored
# as a positive number. ocean_tide.i subtracts it again.
OFFSET = 11000

parser = argparse.ArgumentParser(
    description=__doc__, formatter_class=argparse.RawTextHelpFormatter
)
parser.add_argument("input", help="NetCDF-3 file with the ETOPO1 altitude")
parser.add_argument("output", help="PNG file to write")
parser.add_argument("--pixels-per-degree", type=int, default=4)
args = parser.parse_args()

z = netcdf_file(args.input, "r", mmap=False).variables["altitude"][:].astype(float)
# number of grid intervals per pixel
n = (z.shape[0] - 1) // (180 * args.pixels_per_degree)
if (z.shape[0] - 1) % (180 * args.pixels_per_degree) or z.shape[1] - 1 != 2 * (
    z.shape[0] - 1
):
    raise SystemExit("The grid does not divide into the requested pixels.")


def cell_mean(a, axis):
    """Trapezoidal mean over consecutive groups of n intervals along an axis"""
    a = np.moveaxis(a, axis, 0)
    inner = a[:-1].reshape(-1, n, *a.shape[1:]).sum(axis=1)
    mean = (inner + 0.5 * (a[n::n] - a[:-1:n])) / n
    return np.moveaxis(mean, 0, axis)


pixels = np.rint(cell_mean(cell_mean(z, 0), 1) + OFFSET).astype(np.uint16)
# the data starts at the south pole, the image at the top
Image.fromarray(pixels[::-1]).save(args.output, optimize=True)
