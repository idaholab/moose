//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "FictitiousElementDeletionGenerator.h"
#include "ImmersedIGA.h"
#include "ImmersedMeshGeometry.h"
#include "ImmersedCutCellQuadrature.h"
#include "KDTree.h"
#include "PointContainmentClassifier.h"
#include "SurfaceElementSet.h"

#include "libmesh/elem.h"
#include "libmesh/node.h"
#include "libmesh/mesh_serializer.h"

#include <array>
#include <limits>
#include <algorithm>
#include <cmath>
#include <unordered_map>

registerMooseObject("ImmersedBoundaryMethodApp", FictitiousElementDeletionGenerator);

InputParameters
FictitiousElementDeletionGenerator::validParams()
{
  InputParameters params = ElementDeletionGeneratorBase::validParams();
  params.addClassDescription("Deletes the background mesh elements that lie entirely in the "
                             "fictitious domain of an immersed closed surface.");
  params.addRequiredParam<MeshGeneratorName>(
      "surface", "The closed immersed surface mesh (TRI3 in 3D, EDGE2 in 2D).");
  params.transferParam<MooseEnum>(ImmersedIGA::validParams(), "physical_domain");
  params.addRangeCheckedParam<Real>(
      "tolerance",
      libMesh::TOLERANCE,
      "tolerance > 0",
      "Surface proximity tolerance for cut cells and point classification. Use the same "
      "length tolerance as the point containment user object.");
  params.addParam<MooseEnum>("cut_test",
                             MooseEnum("bounding_box facet_intersection", "bounding_box"),
                             "Identify potential cuts by facet boxes, or clip EDGE2/TRI3 facets "
                             "against tolerance expanded "
                             "affine Cartesian cells to retain only actual facet contact.");
  params.addParam<SubdomainID>(
      "cut_block_id",
      "Optional unused block ID for spans whose boxes intersect a surface facet. "
      "Use with a single material block to specify denser integration on cuts.");
  return params;
}

FictitiousElementDeletionGenerator::FictitiousElementDeletionGenerator(
    const InputParameters & parameters)
  : ElementDeletionGeneratorBase(parameters),
    _surface(getMesh("surface")),
    _domain_is_inside(getParam<MooseEnum>("physical_domain") == "inside")
{
}

std::unique_ptr<MeshBase>
FictitiousElementDeletionGenerator::generate()
{
  // Element pointers must survive the preparation the base class performs before deleting
  if (!_input->is_prepared())
    _input->prepare_for_use();
  // A distributed extraction row can reference an element owned by another rank.
  // Gather only constrained backgrounds while editing their connectivity.
  libMesh::MeshSerializer serializer(*_input, _input->n_constraint_rows() != 0);
  markDeletions(*_input);
  return ElementDeletionGeneratorBase::generate();
}

void
FictitiousElementDeletionGenerator::markDeletions(MeshBase & mesh)
{
  // The surface mesh is only needed during generation
  const std::unique_ptr<MeshBase> surface_mesh = std::move(_surface);
  auto & surface = *surface_mesh;
  // Preparation can partition a distributed mesh. Gather the finalized geometry for each rank.
  if (!surface.is_prepared())
    surface.prepare_for_use();
  if (!surface.is_serial())
    surface.allgather();
  if (!surface.n_active_elem() || surface.mesh_dimension() + 1 != mesh.mesh_dimension())
    paramError("surface",
               "Provide a nonempty surface of dimension one less than the background mesh.");
  const auto set = SurfaceElementSet::fromMesh(surface);
  // The triangle classifier checks manifold topology itself. The 2D ray classifier also
  // requires a closed boundary, but accepts open segment sets when used independently.
  if (surface.mesh_dimension() == 1)
  {
    std::unordered_map<const Node *, unsigned int> degree;
    for (const auto * edge : surface.active_element_ptr_range())
      for (const auto & node : edge->node_ref_range())
        ++degree[&node];
    if (std::any_of(
            degree.begin(), degree.end(), [](const auto & entry) { return entry.second != 2; }))
      paramError("surface",
                 "A closed EDGE2 curve requires exactly two incident edges at every vertex.");
  }
  // The fixed x-ray classifier is robust for triangulated surfaces but supports only TRI3
  const auto method = surface.mesh_dimension() == 2
                          ? PointContainmentClassifier::Method::FIXED_X_RAY
                          : PointContainmentClassifier::Method::PCA_RAY;
  const Real tolerance = getParam<Real>("tolerance");
  const PointContainmentClassifier classifier(surface, &set, method, tolerance);

  const bool clip_facets = getParam<MooseEnum>("cut_test") == "facet_intersection";
  const bool planar = clip_facets && surface.mesh_dimension() == 1;
  const auto & facets = set.elements();
  const Real curve_z = facets.front()->elem().point(0)(2);
  if (planar)
    for (const auto & facet : facets)
      for (const auto & node : facet->elem().node_ref_range())
        if (node(2) != curve_z)
          paramError("cut_test", "The EDGE2 curve must lie in one XY plane.");

  // Enclose each facet's entire box about its centroid, including the corners
  // needed by the conservative bounding_box mode. Match the MOOSE KDTree leaf size.
  KDTree tree(set.centroids(), 10);
  const Real max_surface_radius = ImmersedFacetGeometry::maxRadius(set);

  std::vector<std::array<Real, 3>> clipped, scratch;
  const auto cut = [&](const Elem & elem)
  {
    libMesh::BoundingBox box;
    if (clip_facets)
    {
      const auto cell = ImmersedCartesianGrid::bounds(elem);
      if (!cell)
        paramError("cut_test",
                   "facet_intersection requires affine Cartesian QUAD4/QUAD9 or HEX8/HEX27 cells.");
      box = cell.value();
      if (planar && box.min()(2) != curve_z)
        paramError("cut_test", "The EDGE2 curve and background cells must share an XY plane.");
    }
    else
      box = elem.loose_bounding_box();
    const Point center = 0.5 * (box.min() + box.max());
    // Expanding the box by tolerance in every direction grows its enclosing radius by at most
    // sqrt(dim) * tolerance. The KD tree uses a strict radius test; box overlap includes contact.
    const Real radius = 0.5 * (box.max() - box.min()).norm() + max_surface_radius +
                        std::sqrt(Real(LIBMESH_DIM)) * tolerance;
    std::vector<nanoflann::ResultItem<std::size_t, Real>> candidates;
    tree.radiusSearch(
        center, std::nextafter(radius, std::numeric_limits<Real>::infinity()), candidates);
    for (const auto & candidate : candidates)
    {
      const auto & facet = facets[candidate.first]->elem();
      if (!box.intersects(facet.loose_bounding_box(), tolerance))
        continue;
      if (!clip_facets)
        return true;

      clipped.clear();
      for (const auto & node : facet.node_ref_range())
        clipped.push_back({node(0), node(1), node(2)});
      // Intersection means any nonempty clipped set, including a single vertex or edge.
      // A two vertex polygon traces its segment in both directions with the same support.
      for (unsigned int d = 0; d < elem.dim() && !clipped.empty(); ++d)
      {
        ImmersedFacetClipping::clip(clipped, d, box.min()(d) - tolerance, true, scratch);
        ImmersedFacetClipping::clip(clipped, d, box.max()(d) + tolerance, false, scratch);
      }
      if (!clipped.empty())
        return true;
    }
    return false;
  };

  // Elements of the mesh dimension are tested; the remaining nodes are what survives
  const bool tag_cuts = isParamValid("cut_block_id");
  const auto cut_id = tag_cuts ? getParam<SubdomainID>("cut_block_id") : Elem::invalid_subdomain_id;
  if (tag_cuts)
  {
    std::set<SubdomainID> ids;
    mesh.subdomain_ids(ids);
    if (cut_id == Elem::invalid_subdomain_id || ids.count(cut_id))
      paramError("cut_block_id", "Choose an unused subdomain ID.");
    ids.clear();
    for (const auto * elem : mesh.active_local_element_ptr_range())
      if (elem->dim() == mesh.mesh_dimension())
        ids.insert(elem->subdomain_id());
    mesh.comm().set_union(ids);
    if (ids.size() != 1)
      paramError("cut_block_id", "Tagging cuts requires a single full dimensional input block.");
  }

  const bool has_constraint_rows = mesh.n_constraint_rows() != 0;
  std::unordered_set<const Node *> kept_nodes;
  for (auto * elem : mesh.active_element_ptr_range())
  {
    if (elem->dim() != mesh.mesh_dimension())
      continue;
    const bool is_cut = cut(*elem);
    const bool physical =
        is_cut || classifier.contains(elem->vertex_average()) == _domain_is_inside;
    if (tag_cuts && is_cut)
      elem->subdomain_id() = cut_id;
    if (!physical)
      _deleted_ids.insert(elem->id());
    else if (has_constraint_rows)
      for (const auto & node : elem->node_ref_range())
        kept_nodes.insert(&node);
  }

  if (!has_constraint_rows)
    return;
  auto & rows = mesh.set_constraint_rows();

  // Control NODEELEMs survive if some retained row needs them. Other point, edge and
  // face elements can carry their own physical equations and extraction rows.
  for (const auto & [node, row] : rows)
    for (const auto & [master, coefficient] : row)
      if (master.first->type() == NODEELEM)
        _deleted_ids.insert(master.first->id());

  const auto parent_root = [&](const Elem * elem)
  {
    while (_delete_exteriors && elem->dim() < mesh.mesh_dimension() && elem->interior_parent())
      elem = elem->interior_parent();
    return elem;
  };
  // The base deleter removes exteriors attached to a deleted parent. If an imported
  // master later restores that parent, its attached physical elements also survive.
  std::unordered_multimap<const Elem *, const Elem *> attached;
  for (const auto * elem : mesh.active_element_ptr_range())
    if (elem->dim() < mesh.mesh_dimension() && !_deleted_ids.count(elem->id()))
    {
      const auto * root = parent_root(elem);
      if (_deleted_ids.count(root->id()))
        attached.emplace(root, elem);
      else
        for (const auto & node : elem->node_ref_range())
          kept_nodes.insert(&node);
    }

  std::vector<const Elem *> required;
  const auto keep_masters = [&](const auto & row)
  {
    for (const auto & [master, coefficient] : row)
    {
      const auto * root = parent_root(master.first);
      if (_deleted_ids.erase(root->id()))
        required.push_back(root);
      if (root != master.first && _deleted_ids.erase(master.first->id()))
        required.push_back(master.first);
    }
  };
  for (const auto & [node, row] : rows)
    if (kept_nodes.count(node))
      keep_masters(row);
  while (!required.empty())
  {
    const Elem * elem = required.back();
    required.pop_back();
    const auto [begin, end] = attached.equal_range(elem);
    for (auto it = begin; it != end; ++it)
      required.push_back(it->second);
    for (const auto & node : elem->node_ref_range())
      if (kept_nodes.insert(&node).second)
        if (const auto row = rows.find(&node); row != rows.end())
          keep_masters(row->second);
  }

  for (auto it = rows.begin(); it != rows.end();)
    if (kept_nodes.count(it->first))
      ++it;
    else
      it = rows.erase(it);
}

bool
FictitiousElementDeletionGenerator::shouldDelete(const Elem * elem)
{
  return _deleted_ids.count(elem->id());
}
