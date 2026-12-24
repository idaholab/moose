//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "SWEFluxUtils.h"
#include "InputParameters.h"
#include "FaceInfo.h"

#include "libmesh/elem.h"

namespace SWE
{
MooseEnum
fluxTypeOptions()
{
  return MooseEnum("hll hllc", "hllc");
}

InputParameters
fluxParams()
{
  InputParameters params = emptyInputParameters();
  params.addRequiredCoupledVar("hu", "x-momentum per unit area, h*u");
  params.addRequiredCoupledVar("hv", "y-momentum per unit area, h*v");
  params.addCoupledVar("hw",
                       "z-momentum per unit area, h*w. This is required on a surface mesh embedded "
                       "in three dimensions, where the momentum is a Cartesian vector tangent to "
                       "the surface.");
  params.addParam<MooseFunctorName>(
      "bathymetry",
      "0",
      "Bed elevation. This must be a finite volume variable for the scheme to preserve a lake at "
      "rest over a non-flat bed.");
  // standard acceleration of gravity in m/s^2
  params.addParam<MooseFunctorName>("gravity", "9.81", "Gravitational acceleration");
  params.addParam<MooseEnum>("flux", fluxTypeOptions(), "Approximate Riemann solver");
  // a depth of one micrometer in SI units, far below any resolved flow depth
  params.addRangeCheckedParam<Real>(
      "dry_depth",
      1e-6,
      "dry_depth>0",
      "Water depth below which the velocity is reduced continuously to zero instead of being the "
      "ratio of momentum and depth");
  return params;
}

libMesh::VectorValue<Real>
surfaceNormal(const libMesh::Elem & elem)
{
  // Newell's method: the sum of the cross products of consecutive vertex positions is twice the
  // vector area of the polygon, which is also defined for non-planar quadrilaterals
  libMesh::VectorValue<Real> normal;
  const auto n = elem.n_vertices();
  for (const auto i : make_range(n))
    normal += elem.point(i).cross(elem.point((i + 1) % n));
  return normal.unit();
}

FaceFrame
faceFrame(const FaceInfo & fi, const bool embedded_surface)
{
  FaceFrame frame;

  if (!embedded_surface)
  {
    frame.n_elem = frame.n_neighbor = fi.normal();
    frame.t = libMesh::VectorValue<Real>(-fi.normal()(1), fi.normal()(0), 0);
    return frame;
  }

  // the end points of the face are the first two nodes of the side
  const auto nodes = fi.elem().nodes_on_side(fi.elemSideID());
  frame.t = (fi.elem().point(nodes[1]) - fi.elem().point(nodes[0])).unit();

  // normal to the face within the plane of the cell, oriented along the given direction
  const auto in_plane_normal =
      [&](const libMesh::Elem & elem, const libMesh::VectorValue<Real> & direction)
  {
    const auto n = frame.t.cross(surfaceNormal(elem));
    return n * direction >= 0 ? n : libMesh::VectorValue<Real>(-n);
  };

  frame.n_elem = in_plane_normal(fi.elem(), fi.faceCentroid() - fi.elemCentroid());
  frame.n_neighbor = fi.neighborPtr()
                         ? in_plane_normal(fi.neighbor(), fi.neighborCentroid() - fi.faceCentroid())
                         : frame.n_elem;
  return frame;
}
} // namespace SWE
