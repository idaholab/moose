//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "ImmersedIGA.h"
#include "FEProblemBase.h"
#include "NonlinearSystemBase.h"
#include "BoundaryMeshBuilder.h"
#include "ImmersedMeshGeometry.h"
#include "ImmersedCutCellQuadrature.h"
#include "PointInPolyhedronCheckUO.h"
#include "PointInSurfaceCheckInterface.h"
#include "ThreadedGeneralUserObject.h"
#include "SurfaceElementSet.h"

#include "libmesh/elem.h"
#include "libmesh/quadrature_gauss.h"

#include <algorithm>
#include <mutex>

InputParameters
ImmersedIGA::validParams()
{
  InputParameters params = emptyInputParameters();
  params.addRequiredParam<UserObjectName>(
      "in_out_test",
      "User object classifying points against the immersed surface, such as a "
      "PointInPolyhedronCheckUO built on an STL surface mesh.");
  MooseEnum domain("inside outside");
  params.addRequiredParam<MooseEnum>(
      "physical_domain",
      domain,
      "Which side of the immersed surface is the physical domain; the other side is the "
      "fictitious domain.");
  params.addRangeCheckedParam<Real>(
      "outside_factor",
      1e-10,
      "outside_factor > 0 & outside_factor < 1",
      "Multiplier applied to quadrature weights in the fictitious domain.");
  params.addParam<MooseEnum>(
      "volume_quadrature",
      MooseEnum("indicator moments", "moments"),
      "Volume rule. moments fits the exact polynomial moments of each cut cell at the standard "
      "Gauss points: closed EDGE2 loops on Cartesian quadrilaterals in 2D, or a closed TRI3 "
      "surface with point_containment_method = fixed_x_ray on Cartesian hexahedra in 3D; the "
      "fitted weights can be negative. indicator samples the indicator at the Gauss points; it "
      "works on any background but can miss thin cuts and limits the convergence rate. Faces "
      "always use the indicator weights.");
  return params;
}

ImmersedIGA::ImmersedIGA(const InputParameters & params)
  : XFEMInterface(params),
    _in_out_test(dynamic_cast<const PointInSurfaceCheckInterface *>(
        &_fe_problem->getUserObjectBase(params.get<UserObjectName>("in_out_test")))),
    _domain_is_inside(params.get<MooseEnum>("physical_domain") == "inside"),
    _outside_factor(params.get<Real>("outside_factor"))
{
  if (!_in_out_test)
    mooseError("[ImmersedIGA]: the 'in_out_test' user object '",
               params.get<UserObjectName>("in_out_test"),
               "' does not classify points against a surface.");
  const auto & quadrature = params.get<MooseEnum>("volume_quadrature");
  if (quadrature != "indicator")
  {
    const auto * classifier = dynamic_cast<const PointInPolyhedronCheckUO *>(_in_out_test);
    if (!classifier)
      mooseError("Cut cell volume integration requires a mesh backed PointInPolyhedronCheckUO. Set "
                 "[ImmersedIGA] volume_quadrature = indicator to use another classifier.");
    const auto dimension = _fe_problem->mesh().dimension();
    if (dimension != 2 && dimension != 3)
      mooseError("Cut cell volume integration requires a 2D or 3D Cartesian background. Set "
                 "[ImmersedIGA] volume_quadrature = indicator for other backgrounds.");
    if (dimension == 3 &&
        classifier->getParam<MooseEnum>("point_containment_method") != "fixed_x_ray")
      mooseError("3D cut cell integration requires a closed TRI3 surface and "
                 "point_containment_method = fixed_x_ray on the classifier. Set "
                 "[ImmersedIGA] volume_quadrature = indicator to use another classifier.");
    _polygon_builder = &_fe_problem->getUserObject<BoundaryMeshBuilder>(
        classifier->getParam<UserObjectName>("builder"));
  }
  // XFEMInterface receives one shared hook and supplies no assembly thread ID.
  if (_fe_problem->numThreads() > 1 &&
      dynamic_cast<const ThreadedGeneralUserObject *>(_in_out_test))
    mooseError("[ImmersedIGA] requires a thread safe shared classifier for multithreaded "
               "assembly. Use a mesh based classifier or run a per thread classifier with "
               "one thread per MPI rank.");
}

bool
ImmersedIGA::inPhysicalDomain(const Point & p) const
{
  return _in_out_test->contains(p) == _domain_is_inside;
}

Real
ImmersedIGA::indicator(const Point & p) const
{
  return inPhysicalDomain(p) ? 1.0 : _outside_factor;
}

bool
ImmersedIGA::computeWeights(MooseArray<Real> & weights,
                            const Elem & elem,
                            const unsigned int side,
                            const MooseArray<Point> & q_points,
                            const libMesh::QBase * volume_rule)
{
  const auto n_qp = q_points.size();
  if (_polygon_builder && volume_rule && elem.dim() == _fe_problem->mesh().dimension() &&
      volume_rule->type() != libMesh::QGAUSS)
    mooseError("Moment integration requires a GAUSS volume quadrature rule.");
  const auto key = std::make_pair(elem.id(), side);

  // An entry is valid only for the exact points it was built from, which detects a changed
  // quadrature rule or a moved or renumbered element
  const auto matches = [&q_points](const CachedWeights & entry)
  {
    return entry.points.size() == q_points.size() &&
           std::equal(entry.points.begin(), entry.points.end(), q_points.data());
  };

  const auto copy_out = [&weights](const CachedWeights & entry)
  {
    if (entry.any_fictitious)
      weights = entry.alpha;
    return entry.any_fictitious;
  };

  {
    libMesh::Threads::spin_mutex::scoped_lock lock(_cache_mutex);
    const auto it = _cache.find(key);
    if (it != _cache.end() && matches(it->second))
      return copy_out(it->second);
  }

  // Classify outside the lock; two threads may both compute the same entry, which is harmless
  CachedWeights entry;
  entry.points.assign(q_points.data(), q_points.data() + n_qp);
  entry.alpha.resize(n_qp);
  entry.any_fictitious = false;
  if (_polygon_builder && volume_rule && elem.dim() == _fe_problem->mesh().dimension())
  {
    if (elem.dim() == 2)
      polygonWeights(entry, elem, *volume_rule);
    else
      polyhedronWeights(entry, elem, *volume_rule);
  }
  else
    for (const auto qp : make_range(n_qp))
    {
      entry.alpha[qp] = indicator(q_points[qp]);
      entry.any_fictitious = entry.any_fictitious || entry.alpha[qp] != 1.0;
    }

  const bool any_fictitious = copy_out(entry);
  libMesh::Threads::spin_mutex::scoped_lock lock(_cache_mutex);
  _cache[key] = std::move(entry);
  return any_fictitious;
}

bool
ImmersedIGA::getXFEMWeights(MooseArray<Real> & weights,
                            const Elem * elem,
                            libMesh::QBase * qrule,
                            const MooseArray<Point> & q_points)
{
  return computeWeights(weights, *elem, libMesh::invalid_uint, q_points, qrule);
}

bool
ImmersedIGA::getXFEMFaceWeights(MooseArray<Real> & weights,
                                const Elem * elem,
                                libMesh::QBase * /*qrule*/,
                                const MooseArray<Point> & q_points,
                                unsigned int side)
{
  return computeWeights(weights, *elem, side, q_points);
}

void
ImmersedIGA::uniformWeights(CachedWeights & entry, bool inside) const
{
  entry.any_fictitious = inside != _domain_is_inside;
  if (!entry.any_fictitious)
    return;
  std::fill(entry.alpha.begin(), entry.alpha.end(), _outside_factor);
}

void
ImmersedIGA::polygonWeights(CachedWeights & entry, const Elem & elem, const libMesh::QBase & rule)
{
  using namespace ImmersedPolygonQuadrature;
  const auto bounds = ImmersedCartesianGrid::rectangle(elem);
  if (!bounds)
    mooseError(
        "volume_quadrature = moments requires an axis aligned affine QUAD4 or QUAD9 background.");
  const Box box{bounds->min()(0), bounds->max()(0), bounds->min()(1), bounds->max()(1)};

  // User objects finish their initialSetup before quadrature based assembly starts. The
  // builder owns the (possibly gathered) geometry for the lifetime of this static domain.
  std::call_once(_polygon_setup,
                 [&]()
                 {
                   std::vector<Segment> segments;
                   for (const auto * edge : _polygon_builder->mesh().active_element_ptr_range())
                   {
                     if (edge->type() != libMesh::EDGE2)
                       mooseError("volume_quadrature = moments requires a closed EDGE2 mesh.");
                     const auto & a = edge->point(0);
                     const auto & b = edge->point(1);
                     if (a(2) != bounds->min()(2) || b(2) != bounds->min()(2))
                       mooseError("volume_quadrature = moments requires the polygon and background "
                                  "in the same XY plane.");
                     segments.push_back({a(0), a(1), b(0), b(1)});
                   }
                   try
                   {
                     validateLoops(segments);
                   }
                   catch (const std::invalid_argument & e)
                   {
                     mooseError("Invalid polygon for volume_quadrature = moments: ", e.what());
                   }
                   _segments = std::move(segments);
                 });

  const auto & column = [&]() -> const std::vector<Segment> &
  {
    libMesh::Threads::spin_mutex::scoped_lock lock(_cache_mutex);
    auto [it, inserted] = _columns.try_emplace({box.xmin, box.xmax});
    if (inserted)
      for (const auto & s : _segments)
        if (std::max(s.x0, s.x1) >= box.xmin && std::min(s.x0, s.x1) <= box.xmax)
          it->second.push_back(s);
    return it->second;
  }();

  if (std::none_of(
          column.begin(),
          column.end(),
          [&](const Segment & s)
          { return std::max(s.y0, s.y1) >= box.ymin && std::min(s.y0, s.y1) <= box.ymax; }))
  {
    // No boundary crosses this rectangle. A half open parity ray through its center
    // avoids assigning an entirely exterior cell to the finite width ON tolerance band.
    const auto center = elem.vertex_average();
    bool inside = false;
    for (const auto & s : column)
      if ((s.x0 > center(0)) != (s.x1 > center(0)))
      {
        const auto t = (center(0) - s.x0) / (s.x1 - s.x0);
        if ((1 - t) * (s.y0 - center(1)) + t * (s.y1 - center(1)) > 0)
          inside = !inside;
      }
    return uniformWeights(entry, inside);
  }

  const ImmersedGaussGrid grid(elem, rule);
  checkGaussPoints(grid.nodes.size());
  std::vector<double> fitted;
  // The loops were validated at setup; a failure here is a degenerate cut, reported per element
  try
  {
    fitted =
        momentWeights(column, box, grid.nodes, grid.weights, _domain_is_inside, _outside_factor);
  }
  catch (const std::exception & e)
  {
    mooseError("Cut cell integration failed on element ", elem.id(), ": ", e.what());
  }
  grid.multipliers(fitted, entry.alpha);
  entry.any_fictitious = true;
}

// Assemble three dimensional rules from the projected facet columns.
namespace
{
std::pair<Point, Real>
projectedBall(Real xmin, Real xmax, Real ymin, Real ymax)
{
  const Point center(0.5 * xmin + 0.5 * xmax, 0.5 * ymin + 0.5 * ymax, 0);
  // Take the larger half extent about the rounded center on each axis.
  return {center,
          std::hypot(std::max(center(0) - xmin, xmax - center(0)),
                     std::max(center(1) - ymin, ymax - center(1)))};
}
} // namespace

void
ImmersedIGA::polyhedronWeights(CachedWeights & entry,
                               const Elem & elem,
                               const libMesh::QBase & rule)
{
  using namespace ImmersedPolygonQuadrature;
  const auto bounds = ImmersedCartesianGrid::box3D(elem);
  if (!bounds)
    mooseError(
        "volume_quadrature = moments requires an axis aligned affine HEX8 or HEX27 background.");
  const auto & lo = bounds->min();
  const auto & hi = bounds->max();
  const Box3D box{lo(0), hi(0), lo(1), hi(1), lo(2), hi(2)};

  std::call_once(
      _polyhedron_setup,
      [&]()
      {
        // The fixed ray classifier does not initialize the builder's lazy facet set.
        // DistributedMesh::n_active_elem() is collective even after allgather. Build
        // from the already gathered facets because ranks with no volume cells may never enter here.
        const auto range = _polygon_builder->mesh().active_element_ptr_range();
        const std::vector<const Elem *> facets(range.begin(), range.end());
        const auto surface = SurfaceElementSet::fromElements(facets);
        if (!surface.size())
          mooseError("volume_quadrature = moments requires a nonempty closed TRI3 mesh.");
        // Match the MOOSE KDTree leaf size used for the other facet searches.
        KDTree tree(surface.centroids(), 10);
        // Probe each side at 1e-3 facet sizes, the default orientation_offset of
        // ImmersedSurfaceQuadrature: outside the classifier's tolerance band, and close enough
        // to stay on one side of a curved surface.
        const auto normals = ImmersedFacetGeometry::outwardNormals(
            surface, *_in_out_test, true, 1e-3, tree, ImmersedFacetGeometry::maxRadius(surface));
        std::vector<Triangle> triangles;
        triangles.reserve(surface.size());
        std::vector<Point> centers;
        centers.reserve(surface.size());
        Real max_radius = 0;
        const auto xyz = [](const Point & p) { return std::array<Real, 3>{p(0), p(1), p(2)}; };
        for (const auto i : index_range(surface.elements()))
        {
          const auto & facet = surface.elements()[i]->elem();
          const auto & a = facet.point(0);
          const auto & b = facet.point(1);
          const auto & c = facet.point(2);
          Triangle triangle{xyz(a), xyz(b), xyz(c)};
          if ((b - a).cross(c - a) * normals[i] < 0)
            std::swap(triangle.b, triangle.c);
          triangles.push_back(triangle);
          const auto bbox = facet.loose_bounding_box();
          const auto [center, radius] =
              projectedBall(bbox.min()(0), bbox.max()(0), bbox.min()(1), bbox.max()(1));
          centers.push_back(center);
          max_radius = std::max(max_radius, radius);
        }
        _triangles = std::move(triangles);
        _projected_centers = std::move(centers);
        _projected_tree = std::make_unique<KDTree>(_projected_centers, 10);
        _max_projected_radius = max_radius;
      });

  const auto overlaps = [](const Triangle & t, unsigned int d, Real lower, Real upper)
  {
    return std::max({t.a[d], t.b[d], t.c[d]}) >= lower &&
           std::min({t.a[d], t.b[d], t.c[d]}) <= upper;
  };
  // Reuse the projected facet set across z layers. A triangle above the element can
  // contribute to its flux integral even when that triangle does not intersect the element.
  const auto & column = [&]() -> const std::vector<Triangle> &
  {
    const std::array<Real, 4> key{lo(0), hi(0), lo(1), hi(1)};
    {
      libMesh::Threads::spin_mutex::scoped_lock lock(_cache_mutex);
      if (const auto it = _xy_columns.find(key); it != _xy_columns.end())
        return it->second;
    }
    const auto [center, radius] = projectedBall(lo(0), hi(0), lo(1), hi(1));
    std::vector<nanoflann::ResultItem<std::size_t, Real>> neighbors;
    // nanoflann's radius search is strict. Include a small roundoff margin for
    // contact between an enclosing disk and the query disk.
    const Real search_radius =
        (radius + _max_projected_radius) * (1 + 8 * std::numeric_limits<Real>::epsilon());
    _projected_tree->radiusSearch(center, search_radius, neighbors);
    std::vector<Triangle> hits;
    for (const auto & [i, distance] : neighbors)
    {
      const auto & t = _triangles[i];
      if (overlaps(t, 0, lo(0), hi(0)) && overlaps(t, 1, lo(1), hi(1)))
        hits.push_back(t);
    }
    libMesh::Threads::spin_mutex::scoped_lock lock(_cache_mutex);
    return _xy_columns.try_emplace(key, std::move(hits)).first->second;
  }();

  // Outside every projected facet, the column is entirely exterior. In other
  // uncut cells a single classification suffices unless it lies in the ON tolerance band.
  if (std::none_of(column.begin(),
                   column.end(),
                   [&](const Triangle & t) { return overlaps(t, 2, lo(2), hi(2)); }))
  {
    using SurfaceGeometry::SurfaceSide;
    const auto side =
        column.empty() ? SurfaceSide::OUTSIDE : _in_out_test->sideness(elem.vertex_average());
    if (side != SurfaceSide::ON)
      return uniformWeights(entry, side == SurfaceSide::INSIDE);
  }

  const ImmersedGaussGrid grid(elem, rule);
  checkGaussPoints(grid.nodes.size());
  // A Duffy triangle integral of the lifted trivariate cardinal product requires
  // at least ceil(3*n/2) Gauss points per face direction.
  const auto face_count = (3 * grid.nodes.size() + 1) / 2;
  if (2 * face_count - 1 > libMesh::FORTYTHIRD)
    mooseError("volume_quadrature = moments needs a higher face Gauss order than libMesh supports. "
               "Use at most 14 volume points per direction.");
  const auto [face_nodes, face_weights] = ImmersedGaussGrid::lineRule(face_count);
  std::vector<double> fitted;
  try
  {
    fitted = polyhedronMomentWeights(column,
                                     box,
                                     grid.nodes,
                                     grid.weights,
                                     face_nodes,
                                     face_weights,
                                     _domain_is_inside,
                                     _outside_factor);
  }
  catch (const std::exception & e)
  {
    mooseError("Cut cell integration failed on element ", elem.id(), ": ", e.what());
  }
  grid.multipliers(fitted, entry.alpha);
  entry.any_fictitious = true;
}

void
ImmersedIGA::checkGaussPoints(const std::size_t n) const
{
  // The fit is exact for degree n-1 per direction, and the mass and stiffness integrands of a
  // degree p basis have degree 2p
  unsigned int p = 0;
  for (const auto s : make_range(_fe_problem->numNonlinearSystems()))
  {
    const auto & system = _fe_problem->getNonlinearSystemBase(s).system();
    for (const auto v : make_range(system.n_vars()))
      p = std::max(p, static_cast<unsigned int>(system.variable_type(v).order.get_order()));
  }
  if (n < 2 * p + 1)
  {
    // Warn once per run, not once per cut cell
    static std::once_flag warned;
    std::call_once(warned,
                   [&]()
                   {
                     mooseWarning(
                         "volume_quadrature = moments needs ",
                         2 * p + 1,
                         " Gauss points per direction on cut cells for variables of order ",
                         p,
                         ", but the rule has ",
                         n,
                         ". With fewer points the cut cell matrices can be indefinite.");
                   });
  }
}
