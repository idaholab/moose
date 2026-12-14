//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#ifdef MOOSE_MFEM_ENABLED

#include "MFEMTopology.h"
#include "libMeshReducedNamespace.h"

#include <algorithm>
#include <numeric>

namespace
{
std::vector<mfem::Vector>
ConvertVectorOfVectorsToMFEM(const std::vector<std::vector<mfem::real_t>> & vector_of_vectors)
{
  std::vector<mfem::Vector> mfem_vectors;
  for (const auto & vector : vector_of_vectors)
  {
    mfem::Vector mfem_vector(vector.size());
    std::copy(vector.begin(), vector.end(), mfem_vector.begin());
    mfem_vectors.push_back(std::move(mfem_vector));
  }
  return mfem_vectors;
}
}

InputParameters
MFEMTopology::validParams()
{
  InputParameters params = emptyInputParameters();
  params.addParam<std::vector<std::vector<mfem::real_t>>>(
      "lattice_vectors",
      {},
      "Translation vectors matching pairs of equivalent vertices. Each needs as many components "
      "as the spatial dimension of the mesh.");
  params.addParam<std::vector<std::vector<mfem::real_t>>>(
      "rotational_symmetry_axes",
      {},
      "Axes of rotational symmetry, each with three components and passing through the origin. "
      "On meshes of spatial dimension 2 the mesh is rotated about the origin in the xy-plane, so "
      "the axes must be along z. Rotational symmetry identifies vertices without rotating vector "
      "components, so it is only supported for scalar, ND and RT finite element spaces.");
  params.addParam<std::vector<unsigned int>>(
      "rotational_symmetry_orders",
      {},
      "Orders of rotational symmetry about each of the rotational_symmetry_axes. Number of whole "
      "copies of mesh in 2 pi rotation "
      "about each axis of rotational symmetry.");
  // The default matches that of mfem::Mesh::CreatePeriodicVertexMapping
  params.addParam<mfem::real_t>(
      "coincidence_tolerance",
      1e-8,
      "Maximum distance between two coordinates allowed for points to be considered to be "
      "co-incident, as a fraction of the diagonal of the bounding box of the mesh's boundary "
      "vertices.");
  return params;
}

MFEMTopology::MFEMTopology(const InputParameters & parameters)
  : _topology_params(parameters),
    _lattice_vectors(ConvertVectorOfVectorsToMFEM(
        parameters.get<std::vector<std::vector<mfem::real_t>>>("lattice_vectors"))),
    _rotational_symmetry_axes(ConvertVectorOfVectorsToMFEM(
        parameters.get<std::vector<std::vector<mfem::real_t>>>("rotational_symmetry_axes"))),
    _rotational_symmetry_orders(
        parameters.get<std::vector<unsigned int>>("rotational_symmetry_orders")),
    _coincidence_tolerance(parameters.get<mfem::real_t>("coincidence_tolerance"))
{
  // ReportUnpairedSymmetry relies on the lattice vectors being declared first, followed by the
  // rotations in the order of rotational_symmetry_axes
  for (const auto & lattice_vector : _lattice_vectors)
    DeclareTranslationalSymmetry(lattice_vector);

  if (_rotational_symmetry_axes.size() != _rotational_symmetry_orders.size())
    parameters.paramError("rotational_symmetry_orders",
                          "Give one order of rotational symmetry for each of the ",
                          _rotational_symmetry_axes.size(),
                          " rotational_symmetry_axes.");
  for (const auto axis_id : index_range(_rotational_symmetry_axes))
  {
    const auto & rotational_symmetry_axis = _rotational_symmetry_axes[axis_id];
    if (rotational_symmetry_axis.Size() != 3 || rotational_symmetry_axis.Norml2() == 0)
      parameters.paramError("rotational_symmetry_axes",
                            "Rotation axis ",
                            axis_id,
                            " must be a non-zero vector with three components.");
    if (_rotational_symmetry_orders[axis_id] < 2)
      parameters.paramError("rotational_symmetry_orders",
                            "Orders of rotational symmetry must be at least 2.");
    DeclareRotationalSymmetry(_rotational_symmetry_orders[axis_id], rotational_symmetry_axis);
  }
}

void
MFEMTopology::DeclareTranslationalSymmetry(const mfem::Vector & translation)
{
  _periodic = true;
  auto translational_symmetry = std::make_shared<Moose::MFEM::TranslationalSymmetry>(translation);
  _symmetry_transforms.push_back(translational_symmetry);
}

void
MFEMTopology::DeclareRotationalSymmetry(const unsigned int rotational_symmetry_order,
                                        const mfem::Vector & rotation_axis)
{
  _periodic = true;
  _rotationally_periodic = true;
  auto rotational_symmetry =
      std::make_shared<Moose::MFEM::RotationalSymmetry>(rotational_symmetry_order, rotation_axis);
  _symmetry_transforms.push_back(rotational_symmetry);
}

std::vector<int>
MFEMTopology::CreateTopologicallyEquivalentVertexMap(const mfem::Mesh & mesh) const
{
  const int sdim = mesh.SpaceDimension();

  for (const auto i : index_range(_lattice_vectors))
    if (_lattice_vectors[i].Size() != sdim)
      _topology_params.paramError("lattice_vectors",
                                  "Lattice vector ",
                                  i,
                                  " has ",
                                  _lattice_vectors[i].Size(),
                                  " components, but the mesh has spatial dimension ",
                                  sdim,
                                  ".");
  if (sdim == 2)
    for (const auto i : index_range(_rotational_symmetry_axes))
      if (_rotational_symmetry_axes[i](0) != 0 || _rotational_symmetry_axes[i](1) != 0)
        _topology_params.paramError("rotational_symmetry_axes",
                                    "Rotation axis ",
                                    i,
                                    " is not along z, but meshes of spatial dimension 2 can only "
                                    "be rotated in the xy-plane.");

  mfem::Vector coord(sdim), at(sdim), dx(sdim);
  mfem::Vector xMax(sdim), xMin(sdim), xDiff(sdim);
  xMax = -mfem::infinity();
  xMin = mfem::infinity();

  // Get a list of all vertices on the boundary
  std::unordered_set<int> bdr_v;
  for (const auto be : make_range(mesh.GetNBE()))
  {
    mfem::Array<int> dofs;
    mesh.GetBdrElementVertices(be, dofs);

    for (const int v : dofs)
    {
      bdr_v.insert(v);
      coord = mesh.GetVertex(v);
      for (const auto j : make_range(sdim))
      {
        xMax[j] = std::max(xMax[j], coord[j]);
        xMin[j] = std::min(xMin[j], coord[j]);
      }
    }
  }
  add(xMax, -1.0, xMin, xDiff);
  mfem::real_t dia = xDiff.Norml2(); // compute mesh diameter

  // We now identify coincident vertices. Several originally distinct vertices
  // may become coincident under the periodic mapping. One of these vertices
  // will be identified as the "primary" vertex, and all other coincident
  // vertices will be considered as "replicas".

  // replica2primary[v] is the index of the primary vertex of replica `v`
  std::unordered_map<int, int> replica2primary;
  // primary2replicas[v] is a set of indices of replicas of primary vertex `v`
  std::unordered_map<int, std::unordered_set<int>> primary2replicas;

  // Create a KD-tree containing all the boundary vertices
  std::unique_ptr<mfem::KDTreeBase<int, mfem::real_t>> kdtree;
  if (sdim == 1)
    kdtree.reset(new mfem::KDTree1D);
  else if (sdim == 2)
    kdtree.reset(new mfem::KDTree2D);
  else if (sdim == 3)
    kdtree.reset(new mfem::KDTree3D);
  else
    mooseError("Invalid space dimension.");

  // We begin with the assumption that all vertices are primary, and that there
  // are no replicas.
  for (const int v : bdr_v)
  {
    primary2replicas[v];
    kdtree->AddPoint(mesh.GetVertex(v), v);
  }

  kdtree->Sort();

  // Make `r` and all of `r`'s replicas be replicas of `p`. Delete `r` from the
  // list of primary vertices.
  auto make_replica = [&replica2primary, &primary2replicas](int r, int p)
  {
    if (r == p)
      return;

    primary2replicas[p].insert(r);
    replica2primary[r] = p;
    for (const int s : primary2replicas[r])
    {
      primary2replicas[p].insert(s);
      replica2primary[s] = p;
    }
    primary2replicas.erase(r);
  };

  // Iterate over all mesh symmetries
  for (const auto transform_id : index_range(_symmetry_transforms))
  {
    std::size_t n_paired_vertices = 0;
    for (int vi : bdr_v)
    {
      coord = mesh.GetVertex(vi);
      _symmetry_transforms[transform_id]->ApplyTransform(coord, at);
      const int vj = kdtree->FindClosestPoint(at.GetData());
      coord = mesh.GetVertex(vj);
      add(at, -1.0, coord, dx);
      // A vertex mapped onto itself, such as one on a rotation axis, pairs with no other vertex
      if (vi == vj || dx.Norml2() > dia * _coincidence_tolerance)
        continue;

      ++n_paired_vertices;
      // The two vertices vi and vj are coincident.
      // Are vertices `vi` and `vj` already primary?
      const bool pi = primary2replicas.find(vi) != primary2replicas.end();
      const bool pj = primary2replicas.find(vj) != primary2replicas.end();

      if (pi && pj)
      {
        // Both vertices are currently primary
        // Demote `vj` to be a replica of `vi`
        make_replica(vj, vi);
      }
      else if (pi && !pj)
      {
        // `vi` is primary and `vj` is a replica
        const int owner_of_vj = replica2primary[vj];
        // Make `vi` and its replicas be replicas of `vj`'s owner
        make_replica(vi, owner_of_vj);
      }
      else if (!pi && pj)
      {
        // `vi` is currently a replica and `vj` is currently primary
        // Make `vj` and its replicas be replicas of `vi`'s owner
        const int owner_of_vi = replica2primary[vi];
        make_replica(vj, owner_of_vi);
      }
      else
      {
        // Both vertices are currently replicas
        // Make `vj`'s owner and all of its owner's replicas be replicas
        // of `vi`'s owner
        const int owner_of_vi = replica2primary[vi];
        const int owner_of_vj = replica2primary[vj];
        make_replica(owner_of_vj, owner_of_vi);
      }
    }

    if (n_paired_vertices == 0)
      ReportUnpairedSymmetry(transform_id);
  }

  std::vector<int> v2v(mesh.GetNV());
  std::iota(v2v.begin(), v2v.end(), 0);
  for (const auto & r2p : replica2primary)
    v2v[r2p.first] = r2p.second;

  return v2v;
}

void
MFEMTopology::ReportUnpairedSymmetry(const std::size_t transform_id) const
{
  const std::string reason =
      " pairs no boundary vertices of the mesh. Check that it maps one periodic boundary onto "
      "the other, that rotation axes pass through the origin, and that both periodic boundaries "
      "are sidesets of the mesh.";
  const auto n_lattice_vectors = _lattice_vectors.size();
  if (transform_id < n_lattice_vectors)
    _topology_params.paramError("lattice_vectors", "Lattice vector ", transform_id, reason);
  if (transform_id < n_lattice_vectors + _rotational_symmetry_axes.size())
    _topology_params.paramError("rotational_symmetry_axes",
                                "The rotation about axis ",
                                transform_id - n_lattice_vectors,
                                reason);
  mooseError("Symmetry transform ", transform_id, reason);
}

#endif
