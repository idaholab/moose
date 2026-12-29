# This file is part of the MOOSE framework
# https://mooseframework.inl.gov
#
# All rights reserved, see COPYRIGHT for full restrictions
# https://github.com/idaholab/moose/blob/master/COPYRIGHT
#
# Licensed under LGPL 2.1, please see LICENSE for details
# https://www.gnu.org/licenses/lgpl-2.1.html

"""Integrate QUAD4 and QUAD9 Exodus fields on the benchmark polygon."""

import math
import sys
from functools import lru_cache
from pathlib import Path

import numpy as np
from numpy.polynomial.legendre import leggauss
from scipy.io import netcdf_file


def gauss(order):
    """Return Gauss points and weights on the unit interval."""
    points, weights = leggauss(order)
    return (points + 1) / 2, weights / 2


def vertices():
    """Return the ordered vertices of the polygon in flower.i."""
    angles = np.arange(200) * 2 * np.pi / 200
    radius = (0.3 + 0.08 * np.cos(5 * angles))[:, None]
    return 0.5 + radius * np.column_stack([np.cos(angles), np.sin(angles)])


def intervals(origin, directions, spans):
    """Split rays at planes of the uniform background grid."""
    count = len(directions)
    cuts = [np.zeros((count, 1)), np.ones((count, 1))]
    for axis in range(2):
        delta = directions[:, axis, None]
        crossing = np.full((count, spans - 1), np.inf)
        planes = np.arange(1, spans) / spans
        np.divide(planes - origin[axis], delta, out=crossing, where=delta != 0)
        cuts.append(np.clip(crossing, 0, 1))
    edges = np.sort(np.column_stack(cuts), axis=1)
    lengths = np.diff(edges, axis=1)
    # Exclude coincident intersections when a ray passes through a grid vertex.
    ray, interval = np.nonzero(lengths > 1e-14)
    return ray, edges[ray, interval, None], lengths[ray, interval, None]


@lru_cache(maxsize=4)
def quadrature(spans, order):
    """Build volume and wall rules split at the Cartesian grid lines."""
    angles, angular_weights = gauss(order)
    radial, radial_weights = gauss(7)
    center = np.array([0.5, 0.5])
    polygon = vertices()
    points, weights = [], []
    boundary, boundary_weights, normals = [], [], []
    for a, b in zip(polygon, np.roll(polygon, -1, axis=0)):
        tangent = b - a
        length = np.linalg.norm(tangent)
        outward = np.array([tangent[1], -tangent[0]]) / length
        directions = a - center + angles[:, None] * tangent
        ray, start, delta = intervals(center, directions, spans)
        radius = start + delta * radial
        determinant = (a[0] - center[0]) * tangent[1] - (a[1] - center[1]) * tangent[0]
        samples = center + radius[:, :, None] * directions[ray, None, :]
        points.append(samples.reshape(-1, 2))
        weights.append(
            (
                determinant
                * angular_weights[ray, None]
                * delta
                * radius
                * radial_weights
            ).ravel()
        )
        _, start, delta = intervals(a, tangent[None, :], spans)
        arc = start + delta * radial
        boundary.append((a + arc[:, :, None] * tangent).reshape(-1, 2))
        boundary_weights.append((length * delta * radial_weights).ravel())
        normals.append(np.tile(outward, (arc.size, 1)))
    return tuple(
        np.concatenate(parts)
        for parts in (points, weights, boundary, boundary_weights, normals)
    )


def read(path, spans, variable="u"):
    """Recover the nodal polynomial on each active cell in every area block."""
    with netcdf_file(path, mmap=False) as dataset:
        variables = dataset.variables
        if variables["time_whole"].data[-1] != 1:
            raise ValueError("The Exodus file must contain the completed steady solve.")
        xy = np.column_stack([variables["coord" + axis].data for axis in "xy"])
        blocks = [
            block.data
            for name, block in variables.items()
            if name.startswith("connect")
            and block.elem_type in (b"QUAD4", b"QUAD9", b"QUAD")
        ]
        ids = np.concatenate(blocks).astype(int) - 1
        if np.any(ids < 0) or np.any(ids >= len(xy)):
            raise ValueError("Element connectivity references an invalid Exodus node.")
        names = [
            row.tobytes().split(b"\0")[0].decode().strip()
            for row in variables["name_nod_var"].data
        ]
        values = variables["vals_nod_var" + str(names.index(variable) + 1)].data[-1]
        degree = {4: 1, 9: 2}[ids.shape[1]]
        nodes = xy[ids] * spans
        cells = np.rint(nodes.min(axis=1)).astype(int)
        offsets = np.rint((nodes - cells[:, None, :]) * degree).astype(int)
        slot = (degree + 1) * offsets[:, :, 0] + offsets[:, :, 1]
        if (
            not np.allclose(
                nodes, cells[:, None, :] + offsets / degree, rtol=0, atol=1e-8
            )
            or np.any(offsets < 0)
            or np.any(offsets > degree)
            or not np.all(np.sort(slot, axis=1) == np.arange((degree + 1) ** 2))
            or np.any(cells < 0)
            or np.any(cells >= spans)
            or len(np.unique(cells, axis=0)) != len(cells)
        ):
            raise ValueError(
                "Expected distinct uniform Cartesian cells on the specified unit grid."
            )
        coeff = np.full((spans, spans, degree + 1, degree + 1), np.nan)
        coeff[
            cells[:, 0, None], cells[:, 1, None], offsets[:, :, 0], offsets[:, :, 1]
        ] = values[ids]
        return coeff


def field(coeff, points):
    """Evaluate the reconstructed field and its physical gradient."""
    spans = len(coeff)
    degree = coeff.shape[-1] - 1
    if not np.all((points >= 0) & (points <= 1)):
        raise ValueError("Physical samples must lie in the unit box.")
    cells = np.minimum(np.floor(points * spans).astype(int), spans - 1)

    def basis(t):
        if degree == 1:
            ones = np.ones_like(t)
            return np.c_[1 - t, t], spans * np.c_[-ones, ones]
        return (
            np.c_[(1 - t) * (1 - 2 * t), 4 * t * (1 - t), t * (2 * t - 1)],
            spans * np.c_[4 * t - 3, 4 - 8 * t, 4 * t - 1],
        )

    phi_x, dx = basis(points[:, 0] * spans - cells[:, 0])
    phi_y, dy = basis(points[:, 1] * spans - cells[:, 1])
    local = coeff[tuple(cells.T)]
    if not np.isfinite(local).all():
        raise ValueError(
            "At least one physical sample lies in a missing cell "
            "or has a nonfinite value."
        )

    def evaluate(a, b):
        return np.einsum("ni,nij,nj->n", a, local, b)

    return evaluate(phi_x, phi_y), np.c_[evaluate(dx, phi_y), evaluate(phi_x, dy)]


def exact(points):
    """Evaluate the manufactured solution and its gradient."""
    x, y = points.T
    return (
        np.cos(2 * x) * np.sin(3 * y),
        np.c_[-2 * np.sin(2 * x) * np.sin(3 * y), 3 * np.cos(2 * x) * np.cos(3 * y)],
    )


def norm(coeff, spans, order=18):
    """Integrate the field, gradient and wall errors and the polygon area."""
    points, weights, wall, surface_weights, normals = quadrature(spans, order)
    l2 = h1 = 0.0
    for start in range(0, len(weights), 40000):
        group = slice(start, start + 40000)
        values, gradients = field(coeff, points[group])
        ref, grad_ref = exact(points[group])
        l2 += weights[group] @ (values - ref) ** 2
        h1 += weights[group] @ ((gradients - grad_ref) ** 2).sum(axis=1)
    _, grad = field(coeff, wall)
    _, analytic = exact(wall)
    normal_grad = (grad * normals).sum(axis=1)
    ref_grad = (analytic * normals).sum(axis=1)
    wall_error = np.sqrt(
        (surface_weights @ (normal_grad - ref_grad) ** 2)
        / (surface_weights @ ref_grad**2)
    )
    return dict(
        physical_L2=np.sqrt(l2),
        physical_H1=np.sqrt(h1),
        wall_relative_L2=wall_error,
        reference_area=weights.sum(),
    )


if __name__ == "__main__":
    # For the quadratic spline in flower.i with cut-cell volume rules, a split
    # wall rule and derivative-jump stabilization, independent rates are about
    # 3.0 in L2, 2.0 in the H1 seminorm and 2.2 for the relative L2 error in
    # the wall-normal gradient.
    # The optional argument selects the Exodus file prefix.
    prefix = sys.argv[1] if len(sys.argv) > 1 else "flower"
    limits = {"physical_L2": 2.6, "physical_H1": 1.8, "wall_relative_L2": 1.7}
    previous = None
    for spans in (8, 16, 32):
        metrics = norm(read(Path(f"{prefix}{spans}.e"), spans), spans, order=24)
        for key, limit in limits.items():
            error = metrics[key]
            if not math.isfinite(error) or error <= 0:
                raise ValueError(f"Invalid {key} on mesh {spans}: {error}")
            if previous is not None:
                rate = math.log2(previous[key] / error)
                print(f"{spans // 2}->{spans} {key}: {rate:.4f}")
                if rate < limit:
                    raise SystemExit(f"{key} order below required {limit}")
        previous = metrics
