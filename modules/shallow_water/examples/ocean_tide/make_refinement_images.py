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
Writes the images that ocean_tide_graded.i reads to refine its mesh toward shallow water and the
coast, from a bathymetry image written by make_bathymetry_image.py.

Image k of three marks the cells that are refined in step k, from the base refinement plus k - 1
to the base refinement plus k. A pixel is marked (1000) if it lies within a radius of both the
ocean and a bed above a depth limit, which is shallow water or land, and is unmarked (0)
otherwise. The radius keeps the transition between cell sizes at least one cell away from the
coast and from the water that is shallower than the limit.
"""

import argparse

import numpy as np
from PIL import Image

# added to the elevation in meters by make_bathymetry_image.py
OFFSET = 11000

# Depth limits in meters of the three refinement steps. The length of a tidal wave is proportional
# to the square root of the depth, so a quarter of the depth calls for half the cell size. With
# these limits a cell is at most about 1/70 of the M2 wavelength at any depth for a base
# refinement of 6.
DEPTHS = [1000, 250, 60]

# Edge length in degrees of the icosahedron cells after 6 bisections (about 120 km) times 1.2,
# so that the marked band extends more than one cell beyond the shallow water
RADIUS_6 = 1.2

parser = argparse.ArgumentParser(
    description=__doc__, formatter_class=argparse.RawTextHelpFormatter
)
parser.add_argument("input", help="bathymetry image from make_bathymetry_image.py")
parser.add_argument("prefix", help="the images are written to <prefix>_<k>.png")
parser.add_argument(
    "--base-refinement",
    type=int,
    default=6,
    help="value of 'refinement' in ocean_tide_graded.i",
)
args = parser.parse_args()

elevation = np.array(Image.open(args.input)).astype(float) - OFFSET
ny, nx = elevation.shape
pixels_per_degree = nx / 360
latitude = 90 - (np.arange(ny) + 0.5) / pixels_per_degree


def near(mask, radius):
    """Pixels within an angular radius in degrees of a set pixel of the mask"""
    out = np.empty_like(mask)
    # east-west window, wider toward the poles where a degree of longitude is shorter; the
    # cosine is bounded to keep the window finite in the rows next to the poles
    for j in range(ny):
        scale = max(np.cos(np.radians(latitude[j])), 1e-3)
        w = min(nx // 2, int(np.ceil(radius * pixels_per_degree / scale)))
        row = np.concatenate([[0], mask[j, -w:], mask[j], mask[j, :w]])
        count = np.cumsum(row.astype(np.int64))
        out[j] = (count[2 * w + 1 :] - count[:nx]) > 0
    # north-south window
    w = int(np.ceil(radius * pixels_per_degree))
    padded = np.pad(out, ((w + 1, w), (0, 0)), mode="edge")
    count = np.cumsum(padded.astype(np.int64), axis=0)
    return (count[2 * w + 1 :] - count[:ny]) > 0


for k, depth in enumerate(DEPTHS):
    # size of the cells that this step refines
    radius = RADIUS_6 * 2.0 ** (6 - args.base_refinement - k)
    mark = near(elevation > -depth, radius) & near(elevation < 0, radius)
    Image.fromarray((1000 * mark).astype(np.uint16)).save(
        f"{args.prefix}_{k + 1}.png", optimize=True
    )
