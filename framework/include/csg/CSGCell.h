//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#ifdef MOOSE_UNIT_TEST
#include "gtest/gtest.h"
#endif

#include "CSGRegion.h"
#include "CSGTransformationHelper.h"
#include "CSGMaterial.h"

#include <optional>

namespace CSG
{

class CSGUniverse;
class CSGLattice;

/**
 * CSGCell creates an internal representation of a Constructive Solid Geometry (CSG)
 * cell, which represents a region of space filled by a material or void
 */
class CSGCell : public CSGTransformationHelper
{
public:
  /**
   * Constructor for void cell
   *
   * @param name name of cell
   * @param region cell region
   */
  CSGCell(const std::string & name, const CSGRegion & region);

  /**
   * Constructor for Material Cell
   *
   * @param name name of cell
   * @param material CSG material (not a MOOSE material) to use as the cell fill
   * @param region cell region
   */
  CSGCell(const std::string & name, const CSGMaterial & material, const CSGRegion & region);

  /**
   * Constructor for Material Cell with a material given by name
   *
   * @param name name of cell
   * @param mat_name name of the CSG material (not a MOOSE material) to use as the cell fill
   * @param region cell region
   */
  CSGCell(const std::string & name, const std::string & mat_name, const CSGRegion & region);

  /**
   * Constructor for Universe Cell
   *
   * @param name name of cell
   * @param univ universe to be the fill
   * @param region cell region
   */
  CSGCell(const std::string & name, const CSGUniverse * univ, const CSGRegion & region);

  /**
   * @brief Constructor for a Lattice Cell
   *
   * @param name name of cell
   * @param lattice lattice to be the fill
   * @param region cell region
   */
  CSGCell(const std::string & name, const CSGLattice * lattice, const CSGRegion & region);

  /**
   * Destructor
   */
  virtual ~CSGCell() = default;

  /**
   * @brief Get the type of fill for the cell
   *
   * @return fill type
   */
  const std::string getFillType() const { return _fill_type; }

  /**
   * @brief Get the cell fill if fill type is UNIVERSE
   *
   * @return Reference to CSGUniverse fill
   */
  const CSGUniverse & getFillUniverse() const;

  /**
   * @brief Get the cell fill material if fill fype is CSG_MATERIAL
   *
   * @return the cell's CSG material fill
   */
  const CSGMaterial & getFillMaterial() const;

  /**
   * @brief Get the cell fill if fill type is LATTICE
   *
   * @return Reference to CSGLattice fill
   */
  const CSGLattice & getFillLattice() const;

  /**
   * @brief Get the name of the fill, regardless of its type. For a CSG_MATERIAL fill without a
   * material name, this is the material ID as a string. For a VOID fill, this is empty.
   *
   * @return std::string fill name
   */
  std::string getFillName() const;

  /**
   * @brief Get the cell name
   *
   * @return const std::string cell name
   */
  const std::string & getName() const { return _name; }

  /**
   * @brief Get the cell region
   *
   * @return const CSGRegion& region of the cell
   */
  const CSGRegion & getRegion() const { return _region; }

  /**
   * @brief Reset the cell fill to void
   *
   */
  void resetCellFill();

  /**
   * @brief Whether this cell is an engineering unit.
   *
   * Returns false for a plain CSGCell; overridden to return true by the
   * engineering unit types. Used to avoid a dynamic_cast on the common
   * plain-cell comparison path (see operator==).
   *
   * @return true if this object is a CSGEngUnit, otherwise false
   */
  virtual bool isEngUnit() const { return false; }

  /// Operator overload for checking if two CSGCell objects are equal
  bool operator==(const CSGCell & other) const;

  /// Operator overload for checking if two CSGCell objects are not equal
  bool operator!=(const CSGCell & other) const;

protected:
  // set the name of the cell - intentionally not public because
  // name needs to be managed at the CSGCellList level
  void setName(const std::string & name) { _name = name; }

  // update the region of the cell to a new region - not public because
  // it needs to be called from CSGBase so that the surfaces can be checked first.
  void updateRegion(const CSGRegion & region) { _region = region; }

  /**
   * @brief Set the cell fill to a material
   *
   * @param material material fill
   */
  void updateCellFill(const CSGMaterial & material);

  /**
   * @brief Set the cell fill to a material given by name
   *
   * @param mat_name name of material fill
   */
  void updateCellFill(const std::string & mat_name);

  /**
   * @brief Set the cell fill to a universe
   *
   * @param univ universe fill
   */
  void updateCellFill(const CSGUniverse * univ);

  /**
   * @brief Set the cell fill to a lattice
   *
   * @param lattice lattice fill
   */
  void updateCellFill(const CSGLattice * lattice);

  /**
   * @brief Update surface references of cell region based on map of input surface references
   *
   * @param identical_surface_refs map of surface name to surface references that region should be
   *                               defined with
   */
  void updateCellRegionSurfaces(
      std::map<std::string, std::reference_wrapper<const CSGSurface>> & identical_surface_refs);

  /// Name of surface
  std::string _name;

  /// An enum for type of fill for cell region
  MooseEnum _fill_type{"VOID CSG_MATERIAL UNIVERSE LATTICE"};

  /// Fill object if fill is CSG_MATERIAL
  std::optional<CSGMaterial> _fill_material;

  /// Cell region, represented as a CSGRegion object
  CSGRegion _region;

  /// Fill object if fill is CSGUniverse
  const CSGUniverse * _fill_universe;

  /// Fill object if fill is CSGLattice
  const CSGLattice * _fill_lattice;

  friend class CSGCellList; // needed for setName() access
  friend class CSGBase;     // needed for updateRegion() access

#ifdef MOOSE_UNIT_TEST
  /// Friends for unit testing
  ///@{
  FRIEND_TEST(CSGCellTest, testSetName);
  FRIEND_TEST(CSGCellTest, testUpdateRegion);
  FRIEND_TEST(CSGCellTest, testCellEquality);
  FRIEND_TEST(CSGCellTest, testUpdateFill);
  ///@}
#endif
};
} // namespace CSG
