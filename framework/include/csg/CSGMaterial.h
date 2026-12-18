//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "nlohmann/json.h"

#include <optional>
#include <string>

namespace CSG
{

/**
 * CSGMaterial represents the fill of a CSG cell or lattice outer with a CSG material (not a MOOSE
 * material). A CSGMaterial holds an integer material ID, a material name, or both. CSGBase assigns
 * names to materials with an ID from a user-provided map of material ID to material name, replacing
 * any name the material already has, so that both are retained.
 */
class CSGMaterial
{
public:
  /**
   * Construct an ID-only material. Explicit so that integers and booleans are not silently
   * converted to materials.
   *
   * @param id material ID
   */
  explicit CSGMaterial(unsigned int id);

  /**
   * Construct a name-only material. Explicit because CSGUniverse is implicitly constructible from
   * a string, so an implicit conversion here would make the CSGBase methods that are overloaded on
   * material and universe fills ambiguous for string arguments; those methods instead provide
   * std::string overloads.
   *
   * @param name material name
   */
  explicit CSGMaterial(const std::string & name);

  /**
   * Construct a material with both an ID and a name
   *
   * @param id material ID
   * @param name material name
   */
  explicit CSGMaterial(unsigned int id, const std::string & name);

  /// Whether the material has an ID
  bool hasID() const { return _id.has_value(); }

  /// Whether the material has a name
  bool hasName() const { return _name.has_value(); }

  /**
   * @brief Get the material ID; errors if the material has no ID
   *
   * @return material ID
   */
  unsigned int getID() const;

  /**
   * @brief Get the material name; errors if the material has no name
   *
   * @return material name
   */
  const std::string & getName() const;

  /**
   * @brief Set the material name, replacing any existing name
   *
   * @param name material name
   */
  void setName(const std::string & name) { _name = name; }

  /// Operator overload for checking if two CSGMaterial objects are equal (same ID and name)
  friend bool operator==(const CSGMaterial & lhs, const CSGMaterial & rhs);

  /// Operator overload for checking if two CSGMaterial objects are not equal
  friend bool operator!=(const CSGMaterial & lhs, const CSGMaterial & rhs);

private:
  /// Material ID, if any
  std::optional<unsigned int> _id;

  /// Material name, if any
  std::optional<std::string> _name;
};

/**
 * Serialize a CSGMaterial as a JSON object with an "id" key and/or a "name" key, including only
 * the fields that the material has
 */
void to_json(nlohmann::json & json, const CSGMaterial & material);

} // namespace CSG
