//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "AugmentSparsityBetweenElements.h"
#include "libmesh/elem.h"

registerMooseObject("ThermalHydraulicsApp", AugmentSparsityBetweenElements);

InputParameters
AugmentSparsityBetweenElements::validParams()
{
  InputParameters params = RelationshipManager::validParams();
  params.addRequiredParam<std::map<dof_id_type, std::vector<dof_id_type>> *>(
      "_elem_map", "Element to element augmentation map");
  return params;
}

AugmentSparsityBetweenElements::AugmentSparsityBetweenElements(const InputParameters & params)
  : RelationshipManager(params),
    _elem_map(*getParam<std::map<dof_id_type, std::vector<dof_id_type>> *>("_elem_map"))
{
}

AugmentSparsityBetweenElements::AugmentSparsityBetweenElements(
    const AugmentSparsityBetweenElements & other)
  : RelationshipManager(other), _elem_map(other._elem_map)
{
}

std::unique_ptr<libMesh::GhostingFunctor>
AugmentSparsityBetweenElements::clone() const
{
  return _app.getFactory().clone(*this);
}

void
AugmentSparsityBetweenElements::mesh_reinit()
{
  RelationshipManager::mesh_reinit();
}

void
AugmentSparsityBetweenElements::redistribute()
{
}

void
AugmentSparsityBetweenElements::internalInitWithMesh(const MeshBase &)
{
}

std::string
AugmentSparsityBetweenElements::getInfo() const
{
  std::ostringstream oss;
  oss << "AugmentSparsityBetweenElements";
  return oss.str();
}

void
AugmentSparsityBetweenElements::operator()(const MeshBase::const_element_iterator & range_begin,
                                           const MeshBase::const_element_iterator & range_end,
                                           processor_id_type p,
                                           map_type & coupled_elements)
{
  const libMesh::CouplingMatrix * const null_mat = libmesh_nullptr;
  for (const auto & elem : as_range(range_begin, range_end))
  {
    auto it = _elem_map.find(elem->id());
    if (it != _elem_map.end())
    {
      // With a distributed mesh, the partner element may not be known on this rank. The map is
      // symmetric, so ensure that the partner's owner also receives this element, without needing
      // the partner's processor id.
      if (elem->processor_id() != p)
        coupled_elements.insert(std::make_pair(elem, null_mat));

      for (auto & coupled_elem_id : it->second)
      {
        const Elem * coupled_elem = _moose_mesh->queryElemPtr(coupled_elem_id);
        if (coupled_elem && coupled_elem->processor_id() != p)
          coupled_elements.insert(std::make_pair(coupled_elem, null_mat));
      }
    }
  }
}

bool
AugmentSparsityBetweenElements::operator>=(const RelationshipManager & rhs) const
{
  const auto * const rm = dynamic_cast<const AugmentSparsityBetweenElements *>(&rhs);
  if (!rm)
    return false;

  return (_elem_map == rm->_elem_map) && baseGreaterEqual(rhs);
}
