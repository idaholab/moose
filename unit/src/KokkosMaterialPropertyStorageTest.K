//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "gtest_include.h"

#include "AppFactory.h"
#include "FEProblem.h"
#include "KokkosMaterialProperty.h"
#include "KokkosMaterialPropertyStorage.h"
#include "MooseMain.h"
#include "MooseMesh.h"

class KokkosMaterialPropertyStorageTest : public ::testing::Test
{
public:
  KokkosMaterialPropertyStorageTest()
    : _app(Moose::createMooseApp("MooseUnitApp", 0, nullptr)), _factory(_app->getFactory())
  {
    InputParameters mesh_params = _factory.getValidParams("GeneratedMesh");
    mesh_params.set<MooseEnum>("dim") = "2";
    _mesh = _factory.createUnique<MooseMesh>("GeneratedMesh", "moose_mesh", mesh_params);
    _mesh->setMeshBase(_mesh->buildMeshBaseObject());
    _mesh->buildMesh();

    InputParameters problem_params = _factory.getValidParams("FEProblem");
    problem_params.set<MooseMesh *>("mesh") = _mesh.get();
    problem_params.set<std::string>(MooseBase::name_param) = "problem";
    _problem = _factory.create<FEProblem>("FEProblem", "problem", problem_params);
    _app->actionWarehouse().problemBase() = _problem;
  }

protected:
  std::shared_ptr<MooseApp> _app;
  Factory & _factory;
  std::unique_ptr<MooseMesh> _mesh;
  std::shared_ptr<FEProblem> _problem;
};

TEST_F(KokkosMaterialPropertyStorageTest, PropertyName)
{
  const std::string property_name = "property";
  auto property = std::make_shared<Moose::Kokkos::MaterialProperty<Real>>();
  auto & registered_property = _problem->getKokkosMaterialPropertyStorage().addKokkosProperty(
      property_name, typeid(Real), 0, nullptr, property);

  EXPECT_EQ(registered_property.name(), property_name);
}
