//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "gtest_include.h"

#include "KokkosADKernel.h"

#include "MooseMain.h"
#include "AppFactory.h"
#include "FEProblem.h"
#include "MooseMesh.h"
#include "NonlinearSystemBase.h"
#include "AuxiliarySystem.h"

#include "libmesh/coupling_matrix.h"

/**
 * AD kernel reading the value and gradient of its own variable and of a coupled variable, which
 * exposes its slot assignment for inspection
 */
class KokkosADSlotTestKernel : public Moose::Kokkos::ADKernel
{
public:
  /// u, grad u, v, and grad v
  static constexpr unsigned int max_ad_slots = 8;

  static InputParameters validParams()
  {
    InputParameters params = ADKernel::validParams();
    params.addRequiredCoupledVar("v", "The coupled variable");
    return params;
  }

  KokkosADSlotTestKernel(const InputParameters & parameters)
    : ADKernel(parameters),
      _u(adValue()),
      _grad_u(adGradient()),
      _v(adCoupledValue("v")),
      _grad_v(adCoupledGradient("v"))
  {
  }

  template <typename Derived, typename ADDatum>
  KOKKOS_FUNCTION Moose::Kokkos::DenseADReal<ADDatum::slots>
  precomputeQpResidualValue(const unsigned int qp, ADDatum & datum) const
  {
    return _u(datum, qp) * _v(datum, qp) + _grad_u(datum, qp) * _grad_v(datum, qp);
  }

  /// Slot tables of the kernel variable and their slot assignments, for inspection
  ///@{
  const Moose::Kokkos::ADSlotTables & tables() const { return adSlotTables(); }
  unsigned int uSlot(const unsigned int comp = 0) const
  {
    return tables().hostAccessorFirst(comp, _u.registrationIndex());
  }
  unsigned int gradUSlot(const unsigned int comp = 0) const
  {
    return tables().hostAccessorFirst(comp, _grad_u.registrationIndex());
  }
  unsigned int vSlot(const unsigned int comp = 0) const
  {
    return tables().hostAccessorFirst(comp, _v.registrationIndex());
  }
  unsigned int gradVSlot(const unsigned int comp = 0) const
  {
    return tables().hostAccessorFirst(comp, _grad_v.registrationIndex());
  }
  bool registered() const
  {
    return _u.registrationIndex() != libMesh::invalid_uint &&
           _grad_u.registrationIndex() != libMesh::invalid_uint &&
           _v.registrationIndex() != libMesh::invalid_uint &&
           _grad_v.registrationIndex() != libMesh::invalid_uint;
  }
  ///@}

private:
  Moose::Kokkos::ADVariableValue _u;
  Moose::Kokkos::ADVariableGradient _grad_u;
  Moose::Kokkos::ADVariableValue _v;
  Moose::Kokkos::ADVariableGradient _grad_v;
};

registerKokkosADResidualObject("MooseUnitApp", KokkosADSlotTestKernel);

class KokkosADSlotTest : public ::testing::Test
{
public:
  KokkosADSlotTest()
    : _app(Moose::createMooseApp("MooseUnitApp", 0, nullptr)), _factory(_app->getFactory())
  {
    InputParameters mesh_params = _factory.getValidParams("GeneratedMesh");
    mesh_params.set<MooseEnum>("dim") = "2";
    mesh_params.set<unsigned int>("nx") = 1;
    mesh_params.set<unsigned int>("ny") = 1;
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

    for (const auto & name : {"u", "v", "w"})
    {
      InputParameters params = _factory.getValidParams("MooseVariable");
      _problem->addVariable("MooseVariable", name, params);
    }
  }

protected:
  /**
   * Set the coupling matrix of the nonlinear system, build the AD kernel, and run its initial
   * setup
   * @param full Whether the coupling matrix couples u to v
   */
  std::shared_ptr<KokkosADSlotTestKernel> setup(const bool full)
  {
    auto cm = std::make_unique<libMesh::CouplingMatrix>(3);
    for (const auto i : make_range(3))
      (*cm)(i, i) = 1;
    if (full)
    {
      (*cm)(0, 1) = 1;
      (*cm)(1, 0) = 1;
    }

    InputParameters params = _factory.getValidParams("KokkosADSlotTestKernel");
    params.set<NonlinearVariableName>("variable") = "u";
    params.set<std::vector<VariableName>>("v") = {"v"};
    return build(std::move(cm), params);
  }

  /**
   * Build the AD kernel on the variables u and v, coupled to w, where the coupling matrix couples u
   * to w and leaves v uncoupled from w, and run its initial setup
   */
  std::shared_ptr<KokkosADSlotTestKernel> setupMultiVariable()
  {
    auto cm = std::make_unique<libMesh::CouplingMatrix>(3);
    for (const auto i : make_range(3))
      (*cm)(i, i) = 1;
    (*cm)(0, 2) = 1;
    (*cm)(2, 0) = 1;

    InputParameters params = _factory.getValidParams("KokkosADSlotTestKernel");
    params.set<std::vector<NonlinearVariableName>>("variables") = {"u", "v"};
    params.set<std::vector<VariableName>>("v") = {"w"};
    return build(std::move(cm), params);
  }

  /**
   * Set the coupling matrix of the nonlinear system, add the AD kernel, and run its initial setup
   */
  std::shared_ptr<KokkosADSlotTestKernel> build(std::unique_ptr<libMesh::CouplingMatrix> cm,
                                                InputParameters & params)
  {
    _problem->setCouplingMatrix(std::move(cm), 0);
    _problem->addKokkosKernel("KokkosADSlotTestKernel", "kernel", params);

    for (const auto system : make_range(_problem->numNonlinearSystems()))
      _problem->getNonlinearSystemBase(system).system().init();
    _problem->getAuxiliarySystem().system().init();
    _problem->initKokkos();

    auto & warehouse = _problem->getNonlinearSystemBase(0).getKokkosKernelWarehouse();
    auto kernel = std::dynamic_pointer_cast<KokkosADSlotTestKernel>(warehouse.getObjects().front());
    kernel->initialSetup();
    return kernel;
  }

  std::unique_ptr<MooseMesh> _mesh;
  std::shared_ptr<MooseApp> _app;
  Factory & _factory;
  std::shared_ptr<FEProblem> _problem;
};

TEST_F(KokkosADSlotTest, FullCouplingSeedsCoupledVariable)
{
  if (!_problem->mesh().getKokkosMesh())
    GTEST_SKIP() << "Kokkos mesh not available";

  auto kernel = setup(true);
  const auto & blocks = kernel->tables().hostBlocks(0);

  EXPECT_TRUE(kernel->registered());
  EXPECT_EQ(kernel->tables().numSlots(0), 8u);
  ASSERT_EQ(blocks.size(), 4u);

  // Blocks follow registration order: u, grad u, v, grad v
  EXPECT_EQ(kernel->uSlot(), 0u);
  EXPECT_EQ(kernel->gradUSlot(), 1u);
  EXPECT_EQ(kernel->vSlot(), 4u);
  EXPECT_EQ(kernel->gradVSlot(), 5u);
  EXPECT_EQ(blocks[2].var, _problem->getVariable(0, "v").number());
  EXPECT_FALSE(blocks[2].gradient);
  EXPECT_TRUE(blocks[3].gradient);
}

TEST_F(KokkosADSlotTest, DiagonalCouplingLeavesCoupledVariableUnseeded)
{
  if (!_problem->mesh().getKokkosMesh())
    GTEST_SKIP() << "Kokkos mesh not available";

  auto kernel = setup(false);
  const auto & blocks = kernel->tables().hostBlocks(0);

  // The coupled variable is evaluated without derivatives, so no Jacobian block of v is assembled
  EXPECT_TRUE(kernel->registered());
  EXPECT_EQ(kernel->tables().numSlots(0), 4u);
  ASSERT_EQ(blocks.size(), 2u);
  for (const auto & block : blocks)
    EXPECT_EQ(block.var, _problem->getVariable(0, "u").number());

  EXPECT_EQ(kernel->uSlot(), 0u);
  EXPECT_EQ(kernel->gradUSlot(), 1u);
  EXPECT_EQ(kernel->vSlot(), libMesh::invalid_uint);
  EXPECT_EQ(kernel->gradVSlot(), libMesh::invalid_uint);
}

TEST_F(KokkosADSlotTest, MultiVariableKernelHasOneTablePerComponent)
{
  if (!_problem->mesh().getKokkosMesh())
    GTEST_SKIP() << "Kokkos mesh not available";

  auto kernel = setupMultiVariable();
  const auto u = _problem->getVariable(0, "u").number();
  const auto v = _problem->getVariable(0, "v").number();
  const auto w = _problem->getVariable(0, "w").number();

  ASSERT_EQ(kernel->tables().numComponents(), 2u);

  // Component u reads u and the coupled w, which the coupling matrix couples to u
  const auto & u_blocks = kernel->tables().hostBlocks(0);
  EXPECT_EQ(kernel->tables().numSlots(0), 8u);
  ASSERT_EQ(u_blocks.size(), 4u);
  EXPECT_EQ(u_blocks[0].var, u);
  EXPECT_EQ(u_blocks[2].var, w);
  EXPECT_EQ(kernel->vSlot(0), 4u);
  EXPECT_EQ(kernel->gradVSlot(0), 5u);

  // Component v reads v, and w carries no derivatives
  const auto & v_blocks = kernel->tables().hostBlocks(1);
  EXPECT_EQ(kernel->tables().numSlots(1), 4u);
  ASSERT_EQ(v_blocks.size(), 2u);
  for (const auto & block : v_blocks)
    EXPECT_EQ(block.var, v);
  EXPECT_EQ(kernel->uSlot(1), 0u);
  EXPECT_EQ(kernel->gradUSlot(1), 1u);
  EXPECT_EQ(kernel->vSlot(1), libMesh::invalid_uint);
  EXPECT_EQ(kernel->gradVSlot(1), libMesh::invalid_uint);
}
