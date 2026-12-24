//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "ImmersedSurfaceQuadrature.h"
#include "BoundaryMeshBuilder.h"
#include "ImmersedIGA.h"
#include "Assembly.h"
#include "ImmersedMeshGeometry.h"
#include "KDTree.h"
#include "PointInSurfaceCheckInterface.h"
#include "SurfaceElementSet.h"
#include "SurfaceElement.h"
#include "MooseMesh.h"
#include "SetupQuadratureAction.h"

#include "libmesh/elem.h"
#include "libmesh/quadrature_gauss.h"
#include "libmesh/point_locator_base.h"
#include "libmesh/remote_elem.h"

#include <algorithm>
#include <cmath>
#include <limits>

registerMooseObject("ImmersedBoundaryMethodApp", ImmersedSurfaceQuadrature);

InputParameters
ImmersedSurfaceQuadrature::validParams()
{
  InputParameters params = GeneralUserObject::validParams();
  params.addClassDescription("Builds quadrature points, weights, and outward normals on an "
                             "immersed surface mesh and locates them in the background mesh.");
  params.addRequiredParam<UserObjectName>(
      "builder", "BoundaryMeshBuilder providing the immersed surface mesh.");
  const auto iga = ImmersedIGA::validParams();
  params.transferParam<UserObjectName>(iga, "in_out_test");
  params.transferParam<MooseEnum>(iga, "physical_domain");
  MooseEnum order = SetupQuadratureAction::getQuadratureOrderEnum();
  order.assign("FOURTH");
  params.addParam<MooseEnum>("order", order, "Gauss order on each surface element.");
  // The offset is relative to the surface element size: large enough to leave roundoff of the
  // in-out test, small enough to stay on the same side of a curved surface.
  params.addRangeCheckedParam<Real>(
      "orientation_offset",
      1e-3,
      "orientation_offset > 0 & orientation_offset < 0.5",
      "Offset along the normal, relative to the surface element size, used to test which side "
      "of the surface the normal points to.");
  // Smaller pieces sample the trace more densely when a facet crosses background elements.
  params.addRangeCheckedParam<Real>(
      "subdivision_ratio",
      0.5,
      "subdivision_ratio > 0",
      "Surface elements are subdivided until each piece is no larger than this fraction of the "
      "smallest background element size.");
  params.addParam<bool>(
      "partition_on_grid",
      true,
      "Split EDGE2 or TRI3 facets at Cartesian cell faces and integrate each clipped piece "
      "on its physical side element. Replaces uniform surface subdivision. Requires an affine "
      "Cartesian QUAD4/QUAD9 or HEX8/HEX27 background. Set it to false on other backgrounds, "
      "where pieces straddling a cell face are integrated inexactly.");
  params.addParam<std::vector<SubdomainName>>(
      "block",
      {},
      "Background mesh blocks in which surface points are located; defaults to every block of "
      "the mesh dimension, which excludes spline control point elements.");
  // Built once on demand; nothing to execute
  params.set<ExecFlagEnum>("execute_on") = EXEC_INITIAL;
  params.suppressParameter<ExecFlagEnum>("execute_on");
  return params;
}

ImmersedSurfaceQuadrature::ImmersedSurfaceQuadrature(const InputParameters & parameters)
  : GeneralUserObject(parameters),
    _builder(getUserObject<BoundaryMeshBuilder>("builder")),
    _domain_is_inside(getParam<MooseEnum>("physical_domain") == "inside"),
    _order(Moose::stringToEnum<Order>(getParam<MooseEnum>("order"))),
    _orientation_offset(getParam<Real>("orientation_offset")),
    _subdivision_ratio(getParam<Real>("subdivision_ratio")),
    _partition_on_grid(getParam<bool>("partition_on_grid"))
{
}

void
ImmersedSurfaceQuadrature::meshChanged()
{
  _points.clear();
  _surface_measure = 0;
  _built = false;
}

const std::unordered_map<const Elem *, std::vector<ImmersedSurfaceQuadrature::SurfacePoint>> &
ImmersedSurfaceQuadrature::pointsByElement() const
{
  if (!_built)
    build();
  return _points;
}

Real
ImmersedSurfaceQuadrature::surfaceMeasure() const
{
  if (!_built)
    build();
  return _surface_measure;
}

void
ImmersedSurfaceQuadrature::build() const
{
  const auto & base = getUserObjectBase("in_out_test");
  const auto * in_out = dynamic_cast<const PointInSurfaceCheckInterface *>(&base);
  if (!in_out)
    paramError("in_out_test", "The user object does not classify points against a surface.");

  // Restrict the search to volume elements so spline control point elements are never found
  std::set<SubdomainID> blocks;
  const auto & block_names = getParam<std::vector<SubdomainName>>("block");
  if (block_names.empty())
  {
    for (const auto * elem : _fe_problem.mesh().getMesh().active_element_ptr_range())
      if (elem->dim() == _fe_problem.mesh().dimension())
        blocks.insert(elem->subdomain_id());
    _communicator.set_union(blocks);
  }
  else
    for (const auto id : _fe_problem.mesh().getSubdomainIDs(block_names))
      blocks.insert(id);

  const auto & mesh = _fe_problem.mesh().getMesh();
  const auto & surface = _builder.surfaceElementSet();
  const auto & facets = surface.elements();
  const auto & centers = surface.centroids();
  if (facets.empty())
    paramError("builder", "The immersed surface must contain at least one facet.");
  // Use the containment classifier's default k-d tree leaf size.
  KDTree facet_tree(centers, 10);
  const auto max_radius = ImmersedFacetGeometry::maxRadius(surface);
  const auto normals = ImmersedFacetGeometry::outwardNormals(
      surface, *in_out, _domain_is_inside, _orientation_offset, facet_tree, max_radius);

  if (_partition_on_grid)
  {
    buildPartitioned(blocks, facet_tree, max_radius, normals);
    _communicator.sum(_surface_measure);
    _built = true;
    return;
  }

  auto locator = _fe_problem.mesh().getPointLocator();
  locator->enable_out_of_mesh_mode();

  // Locating a point inverts the element map of every candidate the locator's tree visits, which
  // dominates the setup on rational spline meshes. The points of one surface element cluster in
  // a few background elements, so the element that held the previous point and its neighbors are
  // tried first, behind a bounding box test.
  const auto contains = [](const Elem & elem, const Point & p)
  { return elem.loose_bounding_box().contains_point(p) && elem.contains_point(p); };
  const Elem * last = nullptr;
  const auto locate = [&](const Point & p) -> const Elem *
  {
    if (last)
    {
      if (contains(*last, p))
        return last;
      for (const auto * neighbor : last->neighbor_ptr_range())
        if (neighbor && neighbor != libMesh::remote_elem && neighbor->active() &&
            blocks.count(neighbor->subdomain_id()) && contains(*neighbor, p))
          return last = neighbor;
    }
    const Elem * elem = (*locator)(p, &blocks);
    if (elem)
      last = elem;
    return elem;
  };

  // Use the global minimum spacing so every rank constructs the same facet subdivision.
  Real h_min = std::numeric_limits<Real>::max();
  for (const auto * elem : _fe_problem.mesh().getMesh().active_local_element_ptr_range())
    if (elem->dim() == mesh.mesh_dimension() && blocks.count(elem->subdomain_id()))
      h_min = std::min(h_min, elem->hmin());
  _communicator.min(h_min);
  if (!(h_min > 0) || h_min == std::numeric_limits<Real>::max())
    paramError("block", "Select nondegenerate full dimensional background elements.");
  const Real target_size = _subdivision_ratio * h_min;

  std::vector<SurfacePoint> samples;
  std::vector<dof_id_type> elements;
  libMesh::QGauss rule(_builder.mesh().mesh_dimension(), _order);
  for (const auto facet : index_range(facets))
  {
    const Elem & selem = facets[facet]->elem();
    rule.init(selem);
    // Searching a replicated facet on a single rank suffices on a replicated background.
    const bool search = !mesh.is_replicated() || facet % n_processors() == processor_id();
    last = nullptr;
    const Real count = std::ceil(selem.hmax() / target_size);
    if (!(count <= std::numeric_limits<unsigned int>::max()))
      paramError("subdivision_ratio", "The requested surface subdivision exceeds the index range.");
    const auto n_sub = static_cast<unsigned int>(count);
    for (const auto & [point, weight] : subdividedQuadrature(selem, std::max(n_sub, 1u), rule))
    {
      const Elem * elem = search ? locate(point) : nullptr;
      elements.push_back(elem ? elem->id() : DofObject::invalid_id);
      samples.push_back({point, weight, normals[facet]});
    }
  }
  _communicator.min(elements);
  for (const auto i : index_range(samples))
  {
    if (elements[i] == DofObject::invalid_id)
      mooseError("Immersed surface point ",
                 samples[i].point,
                 " lies outside the background mesh. The background mesh must enclose the "
                 "immersed surface.");
    const auto * elem = mesh.query_elem_ptr(elements[i]);
    if (elem && elem->processor_id() == processor_id())
    {
      storePoint(elem, samples[i]);
    }
  }
  _communicator.sum(_surface_measure);
  _built = true;
}

void
ImmersedSurfaceQuadrature::storePoint(const Elem * elem, SurfacePoint sample) const
{
  Real factor;
  coordTransformFactor(_fe_problem.mesh(), elem->subdomain_id(), sample.point, factor);
  sample.weight *= factor;
  if (sample.weight == 0)
    return; // A facet on the RZ axis has zero revolved area and needs no boundary evaluation.
  _surface_measure += sample.weight;
  _points[elem].push_back(sample);
}

void
ImmersedSurfaceQuadrature::buildPartitioned(const std::set<SubdomainID> & blocks,
                                            KDTree & facet_tree,
                                            const Real max_radius,
                                            const std::vector<RealVectorValue> & normals) const
{
  const auto & surface = _builder.surfaceElementSet();
  const auto & facets = surface.elements();
  const auto & mesh = _fe_problem.mesh().getMesh();
  libMesh::QGauss rule(_builder.mesh().mesh_dimension(), _order);
  rule.init(facets.front()->elem());
  std::vector<Real> covered(facets.size());
  std::vector<unsigned int> pieces(facets.size());
  dof_id_type invalid_cell = DofObject::invalid_id;
  std::vector<nanoflann::ResultItem<std::size_t, Real>> candidates;

  for (const auto * elem : mesh.active_local_element_ptr_range())
  {
    if (elem->dim() != mesh.mesh_dimension() || !blocks.count(elem->subdomain_id()))
      continue;
    const auto box = ImmersedCartesianGrid::bounds(*elem);
    if (!box)
    {
      invalid_cell = std::min(invalid_cell, elem->id());
      continue;
    }
    if (!box->intersects(surface.boundingBox()))
      continue;
    const Point center = (box->max() + box->min()) / 2;
    const Real radius = (box->max() - box->min()).norm() / 2 + max_radius;
    facet_tree.radiusSearch(
        center, std::nextafter(radius, std::numeric_limits<Real>::infinity()), candidates);
    for (const auto & candidate : candidates)
    {
      const auto facet = candidate.first;
      const auto & face = facets[facet]->elem();
      const auto emit = [&](const Point & p, Real w) { storePoint(elem, {p, w, normals[facet]}); };
      const auto fraction = face.type() == EDGE2
                                ? ImmersedFacetQuadrature::integrateClippedEdge(
                                      face, *box, normals[facet], rule, emit)
                                : ImmersedFacetQuadrature::integrateClippedTriangle(
                                      face, *box, normals[facet], rule, emit);
      covered[facet] += fraction;
      if (fraction > 0)
        ++pieces[facet];
    }
  }
  _communicator.min(invalid_cell);
  if (invalid_cell != DofObject::invalid_id)
    paramError(
        "partition_on_grid",
        "The selected blocks must consist of affine, axis aligned XY QUAD4 or QUAD9 cells, "
        "or 3D HEX8 or HEX27 cells; set partition_on_grid = false otherwise. Invalid cell ID: ",
        invalid_cell,
        ".");
  _communicator.sum(covered);
  _communicator.sum(pieces);
  for (const auto f : index_range(facets))
    if (std::abs(covered[f] - 1) >
        64 * std::numeric_limits<Real>::epsilon() * std::max(1u, pieces[f]))
      mooseError("Cartesian background cells cover ",
                 covered[f],
                 " of immersed facet ",
                 facets[f]->elem().id(),
                 ". Check the selected blocks and physical side coverage.");
}

std::vector<std::pair<Point, Real>>
ImmersedSurfaceQuadrature::subdividedQuadrature(const Elem & selem,
                                                const unsigned int n,
                                                const libMesh::QBase & rule) const
{
  // Uniform subdivision of the element into n segments (EDGE2) or n^2 triangles (TRI3) through
  // its vertices, each integrated with the requested Gauss rule
  std::vector<std::pair<Point, Real>> samples;
  const auto & points = rule.get_points();
  const auto & weights = rule.get_weights();
  const Point & origin = selem.point(0);
  const Point du = (selem.point(1) - origin) / n;
  if (selem.type() == EDGE2)
  {
    samples.reserve(n * points.size());
    // The libMesh reference edge runs from -1 to +1.
    const Real jac = du.norm() / 2;
    for (const auto i : make_range(n))
      for (const auto q : index_range(points))
        samples.emplace_back(origin + (i + (points[q](0) + 1) / 2) * du, jac * weights[q]);
  }
  else if (selem.type() == TRI3)
  {
    samples.reserve(std::size_t(n) * n * points.size());
    const Point dv = (selem.point(2) - origin) / n;
    const Real jac = du.cross(dv).norm();
    // The reference right triangle has area one half; its Gauss weights already include this.
    for (const auto j : make_range(n))
      for (const auto i : make_range(n - j))
      {
        const Point base = origin + i * du + j * dv;
        for (const auto q : index_range(points))
          samples.emplace_back(base + points[q](0) * du + points[q](1) * dv, jac * weights[q]);
        if (i + j + 1 < n)
          for (const auto q : index_range(points))
            samples.emplace_back(base + (1 - points[q](1)) * du +
                                     (points[q](0) + points[q](1)) * dv,
                                 jac * weights[q]);
      }
  }
  else
    mooseError("ImmersedSurfaceQuadrature supports only TRI3 and EDGE2 surface elements.");
  return samples;
}
