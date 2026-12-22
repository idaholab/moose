//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "CSGUniverseEngUnit.h"
#include "CSGBase.h"

namespace CSG
{

/**
 * DuctedPinEngUnit is a CSGUniverseEngUnit that represents a pin cell structure
 * (concentric cylinders surrounded by concentric ducted regions) using basic
 * engineering-scale attributes, including geometry type (hex or square), ring radii,
 * duct apothems, axial boundaries, and fill materials for each radial and axial region
 * of the pin structure. This engineering unit supports both 3D and 2D/infinite pin geometries.
 *
 * Implements:
 *   - expandUnit(): creates a universe that represents the pin cell structure
 *   - clone(): returns a deep copy of the pin engineering unit
 *   - getAttributes(): returns duct_apothems, ring_radii, fill_mats, and geometry_type
 */
class DuctedPinEngUnit : public CSGUniverseEngUnit
{
public:
  /**
   * @brief Constructor for DuctedPinEngUnit
   *
   * @param name unique name of the unit
   * @param geometry_type geometry type of pin cell ("Hex" or "Square")
   * @param ring_radii list of ring radii of cylindrical pin regions, which need to be in ascending
   *                   order
   * @param duct_apothems list of duct apothems that surround cylindrical regions in pin, which need
   *                      to be in ascending order
   * @param fill_mats 2-D vector of CSG materials that fill each radial (cylindrical and ducted)
   *                  region (inner index) and axial region (outer index)
   * @param axial_plane_levels list of axial plane levels of extruded pin
   * @param axial_plane_names list of axial plane names of extruded pin
   */
  DuctedPinEngUnit(const std::string & name,
                   const std::string & geometry_type,
                   const std::vector<Real> & ring_radii,
                   const std::vector<Real> & duct_apothems,
                   const std::vector<std::vector<CSGMaterial>> & fill_mats,
                   const std::vector<Real> & axial_plane_levels,
                   const std::vector<std::string> & axial_plane_names);
  /**
   * @brief Return the pin engeering unit attributes for this object.
   *
   * @return map containing: geometry_type (std::string), ring_radii (std::vector<Real>),
   * duct_apothems (std::vector<Real>), fill_mats (std::vector<std::vector<CSGMaterial>>),
   * and axial_plane_levels (std::vector<Real>)
   */
  std::unordered_map<std::string, AttributeVariant> getAttributes() const override;

protected:
  /**
   * @brief Return a deep copy of this unit.
   *
   * @return unique_ptr to a new DuctedPinEngUnit with identical parameters
   */
  std::unique_ptr<CSGUniverseEngUnit> clone() const override;

  /**
   * @brief Get references to the fill materials of each radial and axial region of the pin cell
   *
   * @return references to the CSG materials of this unit
   */
  std::vector<std::reference_wrapper<CSGMaterial>> getMaterials() override;

  /**
   * @brief Represent the pin cell as a single universe that contains cells that define each region
   * of the pin cell structure
   */
  void expandUnit() override;

  /**
   * @brief Get the geometry type as a string
   *
   * @return geometry type string
   */
  const std::string getGeometryTypeString() const { return _geometry_type; }

private:
  /// List of ring radii of pin cell
  const std::vector<Real> _ring_radii;

  /// List of duct apothems of pin cell
  const std::vector<Real> _duct_apothems;

  /// Fill materials of each radial (inner index) and axial (outer index) region of pin cell
  std::vector<std::vector<CSGMaterial>> _fill_mats;

  /// Axial plane levels for an extruded pin cell
  std::vector<Real> _axial_plane_levels;

  /// Axial plane names for an extruded pin cell
  std::vector<std::string> _axial_plane_names;

  /// Geometry type of pin cell structure (hex or square)
  MooseEnum _geometry_type{"Hex Square"};
};

} // namespace CSG
