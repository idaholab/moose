//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "BSplineBoxMeshGenerator.h"
#include "BSplineExtraction.h"
#include "GeneratedMeshGenerator.h"

#include "libmesh/mesh_generation.h"
#include "libmesh/elem.h"
#include "libmesh/node.h"
#include "libmesh/replicated_mesh.h"

#include <array>
#include <limits>
#include <algorithm>

registerMooseObject("ImmersedBoundaryMethodApp", BSplineBoxMeshGenerator);

InputParameters
BSplineBoxMeshGenerator::validParams()
{
  InputParameters params = MeshGenerator::validParams();
  params.addClassDescription("Generates a tensor product B-spline (isogeometric) mesh on a line, "
                             "rectangle, or box for use with RATIONAL_BERNSTEIN variables.");
  const auto box = GeneratedMeshGenerator::validParams();
  params.transferParam<MooseEnum>(box, "dim");
  for (const auto * name : {"xmin", "xmax", "ymin", "ymax", "zmin", "zmax"})
    params.transferParam<Real>(box, name);
  // libMesh supports spline extraction onto Bezier elements of degree 1 and 2
  params.addRangeCheckedParam<unsigned int>(
      "degree", 2, "degree >= 1 & degree <= 2", "Spline degree p in every direction.");
  params.addRangeCheckedParam<unsigned int>("nx", 1, "nx > 0", "Number of elements in x.");
  params.addRangeCheckedParam<unsigned int>("ny", 1, "ny > 0", "Number of elements in y.");
  params.addRangeCheckedParam<unsigned int>("nz", 1, "nz > 0", "Number of elements in z.");
  return params;
}

BSplineBoxMeshGenerator::BSplineBoxMeshGenerator(const InputParameters & parameters)
  : MeshGenerator(parameters),
    _dim(getParam<MooseEnum>("dim")),
    _degree(getParam<unsigned int>("degree")),
    _n_elems(
        {getParam<unsigned int>("nx"), getParam<unsigned int>("ny"), getParam<unsigned int>("nz")}),
    _min({getParam<Real>("xmin"), getParam<Real>("ymin"), getParam<Real>("zmin")}),
    _max({getParam<Real>("xmax"), getParam<Real>("ymax"), getParam<Real>("zmax")})
{
  static const std::array<std::string, 3> upper_parameter = {"xmax", "ymax", "zmax"};
  for (const auto d : make_range(_dim))
    if (_max[d] <= _min[d])
      paramError(upper_parameter[d],
                 "The upper coordinate must exceed the corresponding lower coordinate.");
}

std::unique_ptr<MeshBase>
BSplineBoxMeshGenerator::generate()
{
  // Isogeometric meshes are built and kept replicated, as when read from ExodusII
  auto mesh = buildReplicatedMesh(_dim);
  const unsigned int p = _degree;

  std::array<std::size_t, 3> n_fn{1, 1, 1};
  std::vector<Elem *> controls;
  std::size_t n_control = 1, node_count = 1;
  // build_cube uses unsigned int for its structured node indices.
  const auto index_limit = std::numeric_limits<unsigned int>::max();
  for (const auto d : make_range(_dim))
  {
    const std::size_t n = _n_elems[d];
    if (n > (index_limit / node_count - 1) / p || n + p > controls.max_size() / n_control)
      mooseError("The requested spline mesh exceeds the available node index range.");
    node_count *= p * n + 1;
    n_fn[d] = n + p;
    n_control *= n_fn[d];
  }
  const auto id_limit = std::numeric_limits<dof_id_type>::max();
  if (n_control > id_limit || node_count > id_limit - n_control)
    mooseError("The requested spline mesh exceeds the available node index range.");

  // Generate the same connectivity, shared nodes and sidesets as GeneratedMeshGenerator.
  // Work on the unit box so that knot indices do not depend on physical translations
  // or libMesh's choice of node numbering and local element order.
  static constexpr ElemType linear[] = {EDGE2, QUAD4, HEX8};
  const auto type = linear[_dim - 1];
  mesh->allow_renumbering(false);
  MeshTools::Generation::build_cube(*mesh,
                                    _n_elems[0],
                                    _dim > 1 ? _n_elems[1] : 0,
                                    _dim > 2 ? _n_elems[2] : 0,
                                    0.,
                                    1.,
                                    0.,
                                    1.,
                                    0.,
                                    1.,
                                    p == 1 ? type : Elem::second_order_equivalent_type(type));

  const Real one = 1;
  const auto weight =
      cast_int<unsigned char>(mesh->add_node_datum<Real>("rational_weight", true, &one));
  mesh->set_default_mapping_type(libMesh::RATIONAL_BERNSTEIN_MAP);
  mesh->set_default_mapping_data(weight);
  for (auto * elem : mesh->element_ptr_range())
  {
    elem->set_mapping_type(libMesh::RATIONAL_BERNSTEIN_MAP);
    elem->set_mapping_data(weight);
  }

  // Control point NodeElems get their own block, as when read from ExodusII.
  controls.reserve(n_control);
  for (const auto k : make_range(n_fn[2]))
    for (const auto j : make_range(n_fn[1]))
      for (const auto i : make_range(n_fn[0]))
      {
        const std::size_t idx[] = {i, j, k};
        Point pt;
        for (const auto d : make_range(_dim))
          pt(d) =
              _min[d] + BSplineExtraction::greville(idx[d], _n_elems[d], p) * (_max[d] - _min[d]);
        auto elem = Elem::build(NODEELEM);
        elem->subdomain_id() = 1;
        elem->set_node(0, mesh->add_point(pt));
        controls.push_back(mesh->add_elem(std::move(elem)));
      }

  // A shared Bezier endpoint has the same extraction column from either adjacent span.
  auto & rows = mesh->set_constraint_rows();
  for (const auto id : make_range(node_count))
  {
    auto * node = mesh->node_ptr(id);
    std::array<BSplineExtraction::ControlRange, 3> support;
    for (const auto d : make_range(_dim))
    {
      const auto n = _n_elems[d];
      const auto index = cast_int<unsigned int>(std::llround((*node)(d) * (p * n)));
      const auto span = std::min(index / p, n - 1);
      support[d] = BSplineExtraction::support(span, index - span * p, n, p);
    }
    const auto count = support[0].count * support[1].count * support[2].count;
    const Real coefficient = 1. / count;
    auto & row = rows[node];
    row.reserve(count);
    Point pt;
    for (const auto k : make_range(support[2].count))
      for (const auto j : make_range(support[1].count))
        for (const auto i : make_range(support[0].count))
        {
          const auto index = support[0].first + i +
                             n_fn[0] * (support[1].first + j + n_fn[1] * (support[2].first + k));
          const auto * control = controls[index];
          pt.add_scaled(control->point(0), coefficient);
          row.emplace_back(std::make_pair(control, 0u), coefficient);
        }
    static_cast<Point &>(*node) = pt;
  }
  mesh->set_subdomain_name(0, "bezier");
  mesh->set_subdomain_name(1, "spline_nodes");

  // build_cube prepared the mesh before the extraction rows and control block existed.
  mesh->unset_is_prepared();
  mesh->cache_elem_data();
  return mesh;
}
