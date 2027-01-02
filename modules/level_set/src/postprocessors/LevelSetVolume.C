//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "LevelSetVolume.h"

#include "Assembly.h"
#include "MooseMesh.h"
#include "MooseVariableFE.h"

#include "libmesh/elem.h"

#include <algorithm>
#include <numeric>

registerMooseObject("LevelSetApp", LevelSetVolume);

InputParameters
LevelSetVolume::validParams()
{
  InputParameters params = ElementVariablePostprocessor::validParams();
  params.addClassDescription(
      "Compute the area or volume where a variable is above (outside) or at or below (inside) a "
      "threshold, cutting each element exactly along the linear interpolant on its simplices.");
  params.addParam<Real>(
      "threshold", 0.0, "The level set threshold to consider for computing area/volume.");

  MooseEnum loc("inside=0 outside=1", "inside");
  params.addParam<MooseEnum>("location", loc, "The location of the area/volume to be computed.");
  params.addRangeCheckedParam<unsigned int>(
      "subdivisions",
      1,
      "subdivisions > 0",
      "The number of divisions of each element edge for cutting it into simplices; more follow a "
      "curved contour more closely. Defaults to the order of the variable, or 1 if it is "
      "constant.");
  return params;
}

LevelSetVolume::LevelSetVolume(const InputParameters & parameters)
  : ElementVariablePostprocessor(parameters),
    _threshold(getParam<Real>("threshold")),
    _inside(getParam<MooseEnum>("location") == "inside"),
    _subdivisions(isParamSetByUser("subdivisions")
                      ? getParam<unsigned int>("subdivisions")
                      : std::max(1u, static_cast<unsigned int>(mooseVariable()->feType().order))),
    _dof_values(coupledDofValues("variable")),
    _fe_type(mooseVariable()->feType())
{
}

void
LevelSetVolume::initialize()
{
  _volume = 0;
}

bool
LevelSetVolume::isCut(const Elem & elem)
{
  const unsigned int d = elem.dim();
  return elem.n_vertices() == (1u << d) || elem.n_vertices() == d + 1;
}

const LevelSetVolume::Division &
LevelSetVolume::division(const Elem & elem)
{
  const auto it = _divisions.find(elem.type());
  if (it != _divisions.end())
    return it->second;

  const unsigned int d = elem.dim();
  const unsigned int k = _subdivisions;

  // An edge is a cube-like element, so this is checked first
  const bool cube = elem.n_vertices() == (1u << d);

  // The points of the lattice {0..k}^d are shared by the simplices that touch them, so each is
  // kept once, found by its linear index in the lattice
  Division div;
  std::map<unsigned int, unsigned int> point_index;
  const auto lattice_point = [&](const std::vector<unsigned int> & a)
  {
    unsigned int linear = 0;
    for (unsigned int j = d; j-- > 0;)
      linear = linear * (k + 1) + a[j];

    const auto [it, inserted] = point_index.emplace(linear, div.points.size());
    if (inserted)
    {
      Point p;
      if (cube)
        for (const auto j : make_range(d))
          p(j) = 2. * a[j] / k - 1.;
      else
        for (const auto j : make_range(d))
          p(j) = (j == 0 ? Real(a[0]) : Real(a[j]) - Real(a[j - 1])) / k;
      div.points.push_back(p);
    }
    return it->second;
  };

  // The Kuhn (Freudenthal) triangulation of the lattice: in each cell with corner c there is a
  // simplex for each permutation pi of the axes, with vertices c, c + e_pi0, c + e_pi0 + e_pi1, ...
  // For a simplex element only the simplices of the region a_0 <= a_1 <= ... <= a_(d-1) are kept,
  // which the map above sends onto the reference simplex, leaving k^d of them.
  unsigned int n_cells = 1;
  for (unsigned int j = 0; j < d; ++j)
    n_cells *= k;

  for (const auto cell : make_range(n_cells))
  {
    std::vector<unsigned int> corner(d);
    for (unsigned int j = 0, rest = cell; j < d; ++j, rest /= k)
      corner[j] = rest % k;

    std::vector<unsigned int> permutation(d);
    std::iota(permutation.begin(), permutation.end(), 0);
    do
    {
      std::vector<std::vector<unsigned int>> vertices(1, corner);
      for (const auto axis : permutation)
      {
        vertices.push_back(vertices.back());
        ++vertices.back()[axis];
      }

      if (!cube)
      {
        const bool ordered = std::all_of(vertices.begin(),
                                         vertices.end(),
                                         [](const std::vector<unsigned int> & a)
                                         { return std::is_sorted(a.begin(), a.end()); });
        if (!ordered)
          continue;
      }

      std::vector<unsigned int> simplex;
      for (const auto & a : vertices)
        simplex.push_back(lattice_point(a));
      div.simplices.push_back(simplex);
    } while (std::next_permutation(permutation.begin(), permutation.end()));
  }

  return _divisions.emplace(elem.type(), std::move(div)).first->second;
}

Real
LevelSetVolume::measure(const std::vector<Point> & vertices) const
{
  const unsigned int d = vertices.size() - 1;
  const Point e1 = vertices[1] - vertices[0];

  Real size;
  if (d == 1)
    size = e1.norm();
  else if (d == 2)
    size = e1.cross(vertices[2] - vertices[0]).norm() / 2;
  else
    size = std::abs(e1 * (vertices[2] - vertices[0]).cross(vertices[3] - vertices[0])) / 6;

  const SubdomainID sid = _current_elem->subdomain_id();
  if (_mesh.getCoordSystem(sid) == Moose::COORD_XYZ)
    return size;

  const auto factor = [&](const Point & p)
  {
    Real f;
    coordTransformFactor(_mesh, sid, p, f);
    return f;
  };

  // The factor is 1, 2 pi r or 4 pi r^2: the vertex mean is exact for the linear first two, and
  // Simpson's rule on an edge is exact for all three
  if (d == 1)
    return size *
           (factor(vertices[0]) + 4 * factor(0.5 * (vertices[0] + vertices[1])) +
            factor(vertices[1])) /
           6;

  Real mean = 0;
  for (const auto & p : vertices)
    mean += factor(p);
  return size * mean / vertices.size();
}

Real
LevelSetVolume::outsideMeasure(const std::vector<Point> & vertices,
                               const std::vector<Real> & values) const
{
  // The vertices where the interpolant is positive (outside), and the rest
  std::vector<unsigned int> P, N;
  for (const auto i : index_range(vertices))
    (values[i] > 0 ? P : N).push_back(i);

  if (P.empty())
    return 0;
  if (N.empty())
    return measure(vertices);

  // The point where the interpolant is zero on the edge from positive vertex p to the other n:
  // t = f_p / (f_p - f_n), with f_p > 0 >= f_n so the denominator is positive
  const auto cut = [&](unsigned int p, unsigned int n)
  {
    const Real t = values[p] / (values[p] - values[n]);
    return vertices[p] + t * (vertices[n] - vertices[p]);
  };

  // One positive vertex: the positive region is the simplex of that vertex and its cut points
  if (P.size() == 1)
  {
    std::vector<Point> region(1, vertices[P[0]]);
    for (const auto n : N)
      region.push_back(cut(P[0], n));
    return measure(region);
  }

  // One non-positive vertex: all but the simplex of that vertex and its cut points
  if (N.size() == 1)
  {
    std::vector<Point> region(1, vertices[N[0]]);
    for (const auto p : P)
      region.push_back(cut(p, N[0]));
    return measure(vertices) - measure(region);
  }

  // Two of each: the positive region is the prism p1 a b / p2 c e, with a, b and c, e the cut
  // points on the edges from p1 and p2, split into three tetrahedra
  const auto & p1 = vertices[P[0]];
  const auto & p2 = vertices[P[1]];
  const Point a = cut(P[0], N[0]);
  const Point b = cut(P[0], N[1]);
  const Point c = cut(P[1], N[0]);
  const Point e = cut(P[1], N[1]);
  return measure({p1, p2, c, e}) + measure({p1, a, b, e}) + measure({p1, a, e, c});
}

void
LevelSetVolume::execute()
{
  // Elements that are not cut, such as prisms and pyramids, add the fraction of their quadrature
  // points on the requested side
  if (!isCut(*_current_elem))
  {
    unsigned int count = 0;
    for (_qp = 0; _qp < _u.size(); ++_qp)
      if ((_u[_qp] > _threshold) != _inside)
        ++count;
    _volume += Real(count) / _u.size() * _current_elem_volume;
    return;
  }

  const unsigned int d = _current_elem->dim();
  const Division & div = division(*_current_elem);

  // The shape functions and the physical positions are requested before the first reinit
  auto & fe = _fe[d];
  if (!fe)
  {
    fe = libMesh::FEBase::build(d, _fe_type);
    fe->get_phi();
    fe->get_xyz();
  }
  fe->reinit(_current_elem, &div.points);
  const auto & phi = fe->get_phi();
  const auto & xyz = fe->get_xyz();

  // The variable relative to the threshold at each point of the division
  _values.assign(div.points.size(), 0);
  for (const auto p : index_range(_values))
  {
    _values[p] = -_threshold;
    for (const auto i : index_range(_dof_values))
      _values[p] += _dof_values[i] * phi[i][p];
  }

  // Cut each simplex exactly along the linear interpolant of its vertex values
  for (const auto & simplex : div.simplices)
  {
    _simplex_vertices.clear();
    _simplex_values.clear();
    for (const auto p : simplex)
    {
      _simplex_vertices.push_back(xyz[p]);
      _simplex_values.push_back(_values[p]);
    }

    const Real outside = outsideMeasure(_simplex_vertices, _simplex_values);
    _volume += _inside ? measure(_simplex_vertices) - outside : outside;
  }
}

void
LevelSetVolume::finalize()
{
  gatherSum(_volume);
}

Real
LevelSetVolume::getValue() const
{
  return _volume;
}

void
LevelSetVolume::threadJoin(const UserObject & y)
{
  const auto & pps = cast_ref<const LevelSetVolume &>(y);
  _volume += pps._volume;
}
