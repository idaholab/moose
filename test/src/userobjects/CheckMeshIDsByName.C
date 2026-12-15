//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "CheckMeshIDsByName.h"
#include "MooseMesh.h"

registerMooseObject("MooseTestApp", CheckMeshIDsByName);

InputParameters
CheckMeshIDsByName::validParams()
{
  auto params = GeneralUserObject::validParams();
  params.addRequiredParam<std::vector<SubdomainName>>("subdomain_names", "Subdomains to check.");
  params.addRequiredParam<std::vector<SubdomainID>>("subdomain_ids", "Expected subdomain IDs.");
  params.addRequiredParam<std::vector<BoundaryName>>("boundary_names", "Boundaries to check.");
  params.addRequiredParam<std::vector<BoundaryID>>("boundary_ids", "Expected boundary IDs.");
  return params;
}

void
CheckMeshIDsByName::execute()
{
  const auto check_id =
      [this](const char * kind, const auto & name, const auto expected, const auto actual)
  {
    if (actual != expected)
      mooseError("Expected ", kind, " '", name, "' to have ID ", expected, ", got ", actual, ".");
  };

  const auto & mesh = _fe_problem.mesh();
  for (const auto & [name, expected] :
       getParam<SubdomainName, SubdomainID>("subdomain_names", "subdomain_ids"))
    check_id("subdomain", name, expected, mesh.getSubdomainID(name));

  for (const auto & [name, expected] :
       getParam<BoundaryName, BoundaryID>("boundary_names", "boundary_ids"))
    check_id("boundary", name, expected, mesh.getBoundaryID(name));
}
