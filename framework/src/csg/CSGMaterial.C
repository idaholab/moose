//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "CSGMaterial.h"
#include "MooseError.h"

namespace CSG
{

CSGMaterial::CSGMaterial(unsigned int id) : _id(id) {}

CSGMaterial::CSGMaterial(const std::string & name) : _name(name) {}

CSGMaterial::CSGMaterial(unsigned int id, const std::string & name) : _id(id), _name(name) {}

unsigned int
CSGMaterial::getID() const
{
  if (!hasID())
    mooseError("CSG material '" + *_name + "' has no ID.");
  return *_id;
}

const std::string &
CSGMaterial::getName() const
{
  if (!hasName())
    mooseError("CSG material with ID " + std::to_string(*_id) + " has no name.");
  return *_name;
}

bool
operator==(const CSGMaterial & lhs, const CSGMaterial & rhs)
{
  return (lhs._id == rhs._id) && (lhs._name == rhs._name);
}

bool
operator!=(const CSGMaterial & lhs, const CSGMaterial & rhs)
{
  return !(lhs == rhs);
}

void
to_json(nlohmann::json & json, const CSGMaterial & material)
{
  json = nlohmann::json::object();
  if (material.hasID())
    json["id"] = material.getID();
  if (material.hasName())
    json["name"] = material.getName();
}

} // namespace CSG
