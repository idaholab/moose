//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "gtest_include.h"

#include "ArbitraryQuadrature.h"
#include "Assembly.h"
#include "FEProblem.h"
#include "MooseMain.h"
#include "MooseMesh.h"
#include "XFEMInterface.h"

#include "libmesh/elem.h"

TEST(ArbitraryQuadratureTest, setPointsResetsWeights)
{
  ArbitraryQuadrature rule(1, libMesh::FIRST);
  rule.setPoints({Point(-0.5), Point(0.5)});
  rule.setWeights({2., 3.});

  // New points must not inherit the weights given for the previous ones
  rule.setPoints({Point(-0.25), Point(0.25)});
  ASSERT_EQ(rule.get_weights().size(), 2u);
  for (const auto weight : rule.get_weights())
    EXPECT_EQ(weight, 1.);
}

namespace
{
/// Quadrature weight interface that halves every face weight it is offered
class HalfFaceWeights : public XFEMInterface
{
public:
  using XFEMInterface::XFEMInterface;

  bool update(Real,
              const std::vector<std::shared_ptr<NonlinearSystemBase>> &,
              AuxiliarySystem &) override;
  void initSolution(const std::vector<std::shared_ptr<NonlinearSystemBase>> &,
                    AuxiliarySystem &) override;
  bool getXFEMWeights(MooseArray<Real> &,
                      const Elem *,
                      libMesh::QBase *,
                      const MooseArray<Point> &) override;
  bool getXFEMFaceWeights(MooseArray<Real> & weights,
                          const Elem * elem,
                          libMesh::QBase * qrule,
                          const MooseArray<Point> & q_points,
                          unsigned int side) override;
  bool updateHeal() override { return false; }
};

bool
HalfFaceWeights::update(Real,
                        const std::vector<std::shared_ptr<NonlinearSystemBase>> &,
                        AuxiliarySystem &)
{
  return false;
}

void
HalfFaceWeights::initSolution(const std::vector<std::shared_ptr<NonlinearSystemBase>> &,
                              AuxiliarySystem &)
{
}

bool
HalfFaceWeights::getXFEMWeights(MooseArray<Real> &,
                                const Elem *,
                                libMesh::QBase *,
                                const MooseArray<Point> &)
{
  return false;
}

bool
HalfFaceWeights::getXFEMFaceWeights(MooseArray<Real> & weights,
                                    const Elem *,
                                    libMesh::QBase *,
                                    const MooseArray<Point> & q_points,
                                    unsigned int)
{
  weights.resize(q_points.size());
  for (const auto qp : make_range(q_points.size()))
    weights[qp] = 0.5;
  return true;
}
}

/// One unit square QUAD4 element, whose side 0 runs from (0, 0) to (1, 0)
class ArbitraryFaceReinitTest : public ::testing::Test
{
public:
  ArbitraryFaceReinitTest();

protected:
  /// Reinitialize side 0 of the element at the reference points and check the face rule
  void reinitAndCheck(Assembly & assembly);

  /// Declared first so that it outlives the problem, which the app also holds
  std::unique_ptr<MooseMesh> _mesh;
  std::shared_ptr<MooseApp> _app;
  Factory & _factory;
  std::shared_ptr<FEProblem> _problem;
  /// Reference coordinates on the side, in [-1, 1]
  const std::vector<Point> _reference = {Point(-0.5), Point(0.25), Point(0.75)};
};

ArbitraryFaceReinitTest::ArbitraryFaceReinitTest()
  : _app(Moose::createMooseApp("MooseUnitApp", 0, nullptr)), _factory(_app->getFactory())
{
  InputParameters mesh_params = _factory.getValidParams("GeneratedMesh");
  mesh_params.set<MooseEnum>("dim") = "2";
  _mesh = _factory.createUnique<MooseMesh>("GeneratedMesh", "moose_mesh", mesh_params);
  _mesh->setMeshBase(_mesh->buildMeshBaseObject());
  _mesh->buildMesh();
  _mesh->prepare();

  InputParameters problem_params = _factory.getValidParams("FEProblem");
  problem_params.set<MooseMesh *>("mesh") = _mesh.get();
  problem_params.set<std::string>(MooseBase::name_param) = "problem";
  _problem = _factory.create<FEProblem>("FEProblem", "problem", problem_params);
  _problem->createQRules(libMesh::QGAUSS, libMesh::FIRST, libMesh::FIRST, libMesh::FIRST);
  _app->actionWarehouse().problemBase() = _problem;
}

void
ArbitraryFaceReinitTest::reinitAndCheck(Assembly & assembly)
{
  // The replicated mesh gives every rank this element
  const auto * elem = _mesh->getMesh().elem_ptr(0);
  assembly.setCurrentSubdomainID(elem->subdomain_id());
  assembly.reinit(elem, 0, _reference);

  const auto side = elem->build_side_ptr(0);
  const auto & points = assembly.qPointsFace();
  ASSERT_EQ(points.size(), _reference.size());
  for (const auto qp : index_range(_reference))
  {
    const Point expected =
        side->point(0) + 0.5 * (1 + _reference[qp](0)) * (side->point(1) - side->point(0));
    EXPECT_NEAR((points[qp] - expected).norm(), 0, libMesh::TOLERANCE);
    // A unit weight times the Jacobian 1/2 of the unit edge mapped from [-1, 1]
    EXPECT_NEAR(assembly.JxWFace()[qp], 0.5, libMesh::TOLERANCE);
  }
}

TEST_F(ArbitraryFaceReinitTest, usesReferencePoints) { reinitAndCheck(_problem->assembly(0, 0)); }

TEST_F(ArbitraryFaceReinitTest, keepsArbitraryFaceWeights)
{
  // Arbitrary rules carry the weights their caller chose, so a weight interface must not scale
  // them, as for arbitrary volume rules
  InputParameters params = emptyInputParameters();
  params.addPrivateParam<MooseApp *>(MooseBase::app_param, _app.get());
  params.addPrivateParam<FEProblemBase *>("_fe_problem_base", _problem.get());
  auto & assembly = _problem->assembly(0, 0);
  assembly.setXFEM(std::make_shared<HalfFaceWeights>(params));
  reinitAndCheck(assembly);
}
