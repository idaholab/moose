//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "CSGCell.h"
#include "CSGEngUnit.h"
#include "CSGUniverse.h"
#include "CSGLattice.h"
#include "CSGUtils.h"

namespace CSG
{

CSGCell::CSGCell(const std::string & name, const CSGRegion & region) : _name(name), _region(region)
{
  CSGUtils::checkValidCSGName(name);
  _fill_type = "VOID";
}

CSGCell::CSGCell(const std::string & name, const CSGMaterial & material, const CSGRegion & region)
  : _name(name), _fill_material(material), _region(region)
{
  CSGUtils::checkValidCSGName(name);
  _fill_type = "CSG_MATERIAL";
}

CSGCell::CSGCell(const std::string & name, const std::string & mat_name, const CSGRegion & region)
  : CSGCell(name, CSGMaterial(mat_name), region)
{
}

CSGCell::CSGCell(const std::string & name, const CSGUniverse * univ, const CSGRegion & region)
  : _name(name), _region(region), _fill_universe(univ)
{
  CSGUtils::checkValidCSGName(name);
  _fill_type = "UNIVERSE";
}

CSGCell::CSGCell(const std::string & name, const CSGLattice * lattice, const CSGRegion & region)
  : _name(name), _region(region), _fill_lattice(lattice)
{
  CSGUtils::checkValidCSGName(name);
  _fill_type = "LATTICE";
}

std::string
CSGCell::getFillName() const
{
  if (getFillType() == "UNIVERSE")
    return _fill_universe->getName();
  else if (getFillType() == "LATTICE")
    return _fill_lattice->getName();
  else if (getFillType() == "CSG_MATERIAL")
    return _fill_material->hasName() ? _fill_material->getName()
                                     : std::to_string(_fill_material->getID());
  else
    return "";
}

const CSGUniverse &
CSGCell::getFillUniverse() const
{
  if (getFillType() != "UNIVERSE")
    mooseError("Cell '" + getName() + "' has " + getFillType() + " fill, not UNIVERSE.");
  else
    return *_fill_universe;
}

const CSGMaterial &
CSGCell::getFillMaterial() const
{
  if (getFillType() != "CSG_MATERIAL")
    mooseError("Cell '" + getName() + "' has " + getFillType() + " fill, not CSG_MATERIAL.");
  else
    return *_fill_material;
}

const CSGLattice &
CSGCell::getFillLattice() const
{
  if (getFillType() != "LATTICE")
    mooseError("Cell '" + getName() + "' has " + getFillType() + " fill, not LATTICE.");
  else
    return *_fill_lattice;
}

void
CSGCell::resetCellFill()
{
  _fill_material.reset();
  _fill_universe = nullptr;
  _fill_lattice = nullptr;
  _fill_type = "VOID";
}

void
CSGCell::updateCellFill(const CSGMaterial & material)
{
  resetCellFill();
  _fill_type = "CSG_MATERIAL";
  _fill_material = material;
}

void
CSGCell::updateCellFill(const std::string & mat_name)
{
  updateCellFill(CSGMaterial(mat_name));
}

void
CSGCell::updateCellFill(const CSGUniverse * univ)
{
  resetCellFill();
  _fill_type = "UNIVERSE";
  _fill_universe = univ;
}

void
CSGCell::updateCellFill(const CSGLattice * lattice)
{
  resetCellFill();
  _fill_type = "LATTICE";
  _fill_lattice = lattice;
}

void
CSGCell::updateCellRegionSurfaces(
    std::map<std::string, std::reference_wrapper<const CSGSurface>> & identical_surface_refs)
{
  _region.updateSurfaceReferences(identical_surface_refs);
}

bool
CSGCell::operator==(const CSG::CSGCell & other) const
{
  // If both objects are engineering units, delegate to CSGEngUnit::operator==. The
  // isEngUnit() check keeps the common plain-cell path free of any dynamic_cast;
  // the casts below only run once we know the objects are engineering units.
  if (isEngUnit())
  {
    if (other.isEngUnit())
      return *dynamic_cast<const CSGEngUnit *>(this) == *dynamic_cast<const CSGEngUnit *>(&other);
    return false; // an engineering unit cannot equal a plain cell
  }

  const auto name_eq = this->getName() == other.getName();
  const auto region_eq = this->getRegion() == other.getRegion();
  const auto fill_type_eq =
      (this->getFillType() == other.getFillType()) && (this->getFillName() == other.getFillName());
  const auto transformations_eq = this->getTransformations() == other.getTransformations();
  if (name_eq && region_eq && fill_type_eq && transformations_eq)
  {
    if (this->getFillType() == "CSG_MATERIAL")
      return this->getFillMaterial() == other.getFillMaterial();
    else if (this->getFillType() == "UNIVERSE")
      return this->getFillUniverse() == other.getFillUniverse();
    else if (this->getFillType() == "LATTICE")
      return this->getFillLattice() == other.getFillLattice();
    else
      return true;
  }
  else
    return false;
}

bool
CSGCell::operator!=(const CSG::CSGCell & other) const
{
  return !(*this == other);
}

} // namespace CSG
