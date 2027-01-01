//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "SWELongitudeLatitudeImageSubdomainGenerator.h"

#include "libmesh/elem.h"

#include <algorithm>
#include <cmath>

registerMooseObject("ShallowWaterApp", SWELongitudeLatitudeImageSubdomainGenerator);

InputParameters
SWELongitudeLatitudeImageSubdomainGenerator::validParams()
{
  InputParameters params = MeshGenerator::validParams();
  params.addClassDescription(
      "Samples an image at the east longitude and latitude of each element centroid of a mesh in "
      "Earth-centered Earth-fixed Cartesian coordinates and uses the resulting pixel value as the "
      "subdomain ID of the element.");
  params += MeshBaseImageSampler::validParams();
  params.addRequiredParam<MeshGeneratorName>("input", "The mesh we want to modify");
  // the image covers the whole globe in degrees unless stated otherwise
  params.set<Point>("origin") = Point(-180, -90, 0);
  params.set<Point>("dimensions") = Point(360, 180, 0);
  return params;
}

SWELongitudeLatitudeImageSubdomainGenerator::SWELongitudeLatitudeImageSubdomainGenerator(
    const InputParameters & parameters)
  : MeshGenerator(parameters), MeshBaseImageSampler(parameters), _input(getMesh("input"))
{
}

std::unique_ptr<MeshBase>
SWELongitudeLatitudeImageSubdomainGenerator::generate()
{
  std::unique_ptr<MeshBase> mesh = std::move(_input);

  setupImageSampler(*mesh);

  const Real degree = libMesh::pi / 180;
  for (auto & elem : mesh->active_element_ptr_range())
  {
    const auto p = elem->vertex_average();
    const Point lon_lat(
        std::atan2(p(1), p(0)) / degree, std::atan2(p(2), std::hypot(p(0), p(1))) / degree, 0);
    elem->subdomain_id() = static_cast<subdomain_id_type>(std::round(sample(lon_lat)));
  }

  // On a refined mesh an inactive parent takes the smallest ID among its active descendants.
  // Generators that compare an element with its neighbor of the same level, such as
  // SideSetsBetweenSubdomainsGenerator, would otherwise see the ID the parent had before it was
  // refined.
  std::vector<const Elem *> family;
  for (auto & elem : mesh->element_ptr_range())
    if (!elem->active())
    {
      family.clear();
      elem->active_family_tree(family);
      auto id = family.front()->subdomain_id();
      for (const auto * const descendant : family)
        id = std::min(id, descendant->subdomain_id());
      elem->subdomain_id() = id;
    }

  // Subdomain IDs changed, so cached element data such as the set of mesh subdomains is stale
  mesh->unset_has_cached_elem_data();

  return mesh;
}
