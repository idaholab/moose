//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "ParsedGenerateSideset.h"
#include "Conversion.h"
#include "MeshTraversingUtils.h"
#include "MooseMeshUtils.h"
#include "CastUniquePointer.h"

#include "libmesh/fparser_ad.hh"
#include "libmesh/distributed_mesh.h"
#include "libmesh/elem.h"
#include "libmesh/fe_base.h"

#include <typeinfo>

registerMooseObject("MooseApp", ParsedGenerateSideset);

InputParameters
ParsedGenerateSideset::validParams()
{
  InputParameters params = SideSetsGeneratorBase::validParams();
  params += FunctionParserUtils<false>::validParams();

  params.addRequiredParam<std::string>("combinatorial_geometry",
                                       "Function expression encoding a combinatorial geometry");
  params.addRequiredParam<BoundaryName>("new_sideset_name", "The name of the new sideset");

  params.addParam<std::vector<std::string>>(
      "constant_names", {}, "Vector of constants used in the parsed function");
  params.addParam<std::vector<std::string>>(
      "constant_expressions",
      {},
      "Vector of values for the constants in constant_names (can be an FParser expression)");

  // This sideset generator can only handle a single new sideset name, not a vector of names
  params.suppressParameter<std::vector<BoundaryName>>("new_boundary");

  params.addClassDescription(
      "A MeshGenerator that adds element sides to a sideset if the centroid of the side satisfies "
      "the `combinatorial_geometry` expression.");

  return params;
}

ParsedGenerateSideset::ParsedGenerateSideset(const InputParameters & parameters)
  : SideSetsGeneratorBase(parameters),
    FunctionParserUtils<false>(parameters),
    _function(parameters.get<std::string>("combinatorial_geometry"))
{
  _boundary_names.push_back(getParam<BoundaryName>("new_sideset_name"));

  // Create parsed function
  _func_F = std::make_shared<SymFunction>();
  parsedFunctionSetup(_func_F,
                      _function,
                      "x,y,z",
                      getParam<std::vector<std::string>>("constant_names"),
                      getParam<std::vector<std::string>>("constant_expressions"),
                      comm());

  _func_params.resize(3);
}

std::unique_ptr<MeshBase>
ParsedGenerateSideset::generate()
{
  std::unique_ptr<MeshBase> mesh = std::move(_input);
  setup(*mesh);

  // Get a reference to our BoundaryInfo object for later use
  BoundaryInfo & boundary_info = mesh->get_boundary_info();

  // Get the BoundaryIDs from the mesh
  std::vector<boundary_id_type> boundary_ids =
      MooseMeshUtils::getBoundaryIDs(*mesh, _boundary_names, true);
  mooseAssert(boundary_ids.size() == 1, "Length of boundary_ids should be one");

  // Adds the side to the new sideset if it satisfies all of the requirements
  const auto process_side = [&](const Elem * const elem, const unsigned int side)
  {
    // Cheap checks first: reinitializing the FE object for every side of the mesh is expensive
    if (!elemSideSatisfiesNonNormalRequirements(elem, side, *mesh))
      return;

    if (_using_normal)
    {
      _fe_face->reinit(elem, side);
      // We'll just use the normal of the first qp
      const Point & face_normal = _fe_face->get_normals()[0];
      if (!MeshTraversingUtils::normalsWithinTol(_normal, face_normal, _normal_tol))
        return;
    }

    // check expression
    const auto curr_side = elem->side_ptr(side);
    _func_params[0] = curr_side->vertex_average()(0);
    _func_params[1] = curr_side->vertex_average()(1);
    _func_params[2] = curr_side->vertex_average()(2);
    if (evaluate(_func_F))
    {
      if (_replace)
        boundary_info.remove_side(elem, side);
      boundary_info.add_side(elem, side, boundary_ids[0]);
    }
  };

  // On a distributed mesh, each process modifies only the sides of its own elements, as the
  // neighbors of ghost elements may be remote, and the sides of ghost elements are synchronized
  // afterward. A serial mesh has the same boundary information on every process, so every element
  // is processed.
  const bool serial = mesh->is_serial();
  const auto process_elem = [&](const Elem * const elem)
  { return (serial || elem->processor_id() == mesh->processor_id()); };

  // The candidate sides are all collected before any of them is modified, as that may change the
  // boundaries that they are collected from
  if (const auto included_boundary_sides = getIncludedBoundarySides(*mesh))
  {
    for (const auto & [elem, side] : *included_boundary_sides)
      // check if the element is included
      if (process_elem(elem) &&
          (!_check_subdomains ||
           MeshTraversingUtils::elementSubdomainIdInList(elem, _included_subdomain_ids)))
        process_side(elem, side);
  }
  else
    for (const auto & elem : mesh->active_element_ptr_range())
    {
      // check if the element is included
      if (!process_elem(elem) ||
          (_check_subdomains &&
           !MeshTraversingUtils::elementSubdomainIdInList(elem, _included_subdomain_ids)))
        continue;

      for (const auto side : make_range(elem->n_sides()))
        process_side(elem, side);
    }
  finalize();

  // The sides of ghost elements were not modified on the processors that ghost them
  if (!serial)
    boundary_info.parallel_sync_side_ids();

  boundary_info.sideset_name(boundary_ids[0]) = _boundary_names[0];

  // Only boundary information was modified
  mesh->unset_has_boundary_id_sets();
  return dynamic_pointer_cast<MeshBase>(mesh);
}
