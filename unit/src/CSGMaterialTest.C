//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "gtest/gtest.h"

#include "CSGMaterial.h"

#include "MooseUnitUtils.h"

namespace CSG
{

/// Test construction of ID-only, name-only, and ID-and-name materials and their accessors
TEST(CSGMaterialTest, testConstruct)
{
  {
    const CSGMaterial mat(4);
    ASSERT_TRUE(mat.hasID());
    ASSERT_EQ(4u, mat.getID());
    ASSERT_FALSE(mat.hasName());
    Moose::UnitUtils::assertThrows([&mat]() { mat.getName(); },
                                   "CSG material with ID 4 has no name.");
  }
  {
    const std::string name = "fuel";
    const CSGMaterial mat(name);
    ASSERT_TRUE(mat.hasName());
    ASSERT_EQ(name, mat.getName());
    ASSERT_FALSE(mat.hasID());
    Moose::UnitUtils::assertThrows([&mat]() { mat.getID(); }, "CSG material 'fuel' has no ID.");
  }
  {
    const CSGMaterial mat(5, "fuel");
    ASSERT_EQ(5u, mat.getID());
    ASSERT_EQ("fuel", mat.getName());
  }
}

/// Test setting a name on an existing material
TEST(CSGMaterialTest, testSetName)
{
  // add a name to an ID-only material
  CSGMaterial mat(4);
  mat.setName("fuel");
  ASSERT_EQ(CSGMaterial(4, "fuel"), mat);
  // replace an existing name
  mat.setName("water");
  ASSERT_EQ(CSGMaterial(4, "water"), mat);
}

/// Test the == and != operators
TEST(CSGMaterialTest, testEquality)
{
  ASSERT_TRUE(CSGMaterial(1) == CSGMaterial(1));
  ASSERT_TRUE(CSGMaterial("fuel") == CSGMaterial("fuel"));
  ASSERT_TRUE(CSGMaterial(1) != CSGMaterial(2));
  ASSERT_TRUE(CSGMaterial("fuel") != CSGMaterial("water"));
  // an ID and a name with the same text are different materials
  ASSERT_TRUE(CSGMaterial(1) != CSGMaterial("1"));
  ASSERT_TRUE(CSGMaterial(1, "fuel") == CSGMaterial(1, "fuel"));
  ASSERT_TRUE(CSGMaterial(1, "fuel") != CSGMaterial(1));
  ASSERT_TRUE(CSGMaterial(1, "fuel") != CSGMaterial(1, "water"));
}

/// Test JSON output, which includes only the fields the material has
TEST(CSGMaterialTest, testToJSON)
{
  {
    const nlohmann::json json = CSGMaterial(3);
    ASSERT_EQ(nlohmann::json({{"id", 3}}), json);
  }
  {
    const nlohmann::json json = CSGMaterial("fuel");
    ASSERT_EQ(nlohmann::json({{"name", "fuel"}}), json);
  }
  {
    // vectors of materials serialize element-wise
    const std::vector<CSGMaterial> mats = {CSGMaterial(1), CSGMaterial("fuel")};
    const nlohmann::json json = mats;
    ASSERT_EQ(nlohmann::json::parse(R"([{"id": 1}, {"name": "fuel"}])"), json);
  }
}

} // namespace CSG
