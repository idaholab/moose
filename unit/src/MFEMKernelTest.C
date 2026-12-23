//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#ifdef MOOSE_MFEM_ENABLED

#include "MFEMObjectUnitTest.h"
#include "EquationSystem.h"
#include "MFEMCurlCurlKernel.h"
#include "MFEMDiffusionKernel.h"
#include "MFEMDGDiffusionKernel.h"
#include "MFEMDivDivKernel.h"
#include "MFEMLinearElasticityKernel.h"
#include "MFEMMixedBilinearFormKernel.h"
#include "MFEMMixedScalarCurlKernel.h"
#include "MFEMMixedVectorGradientKernel.h"
#include "MFEMMixedGradGradKernel.h"
#include "MFEMMixedScalarWeakCurlKernel.h"
#include "MFEMMixedVectorMassKernel.h"
#include "MFEMMixedVectorWeakDivergenceKernel.h"
#include "MFEMVectorDomainLFKernel.h"
#include "MFEMVectorFEDomainLFKernel.h"
#include "MFEMVectorFEMassKernel.h"
#include "MFEMVectorFEWeakDivergenceKernel.h"

namespace
{
class ZeroNonlinearIntegrator : public mfem::NonlinearFormIntegrator
{
public:
  void AssembleElementVector(const mfem::FiniteElement & el,
                             mfem::ElementTransformation &,
                             const mfem::Vector &,
                             mfem::Vector & elvect) override
  {
    elvect.SetSize(el.GetDof());
    elvect = 0.0;
  }

  void AssembleElementGrad(const mfem::FiniteElement & el,
                           mfem::ElementTransformation &,
                           const mfem::Vector &,
                           mfem::DenseMatrix & elmat) override
  {
    elmat.SetSize(el.GetDof());
    elmat = 0.0;
  }
};

class TestOffDiagonalLinearKernel : public MFEMMixedBilinearFormKernel
{
public:
  static InputParameters validParams()
  {
    auto params = MFEMMixedBilinearFormKernel::validParams();
    params.addClassDescription("Test-only MFEM mixed kernel with a linear off-diagonal mass term.");
    return params;
  }

  TestOffDiagonalLinearKernel(const InputParameters & parameters)
    : MFEMMixedBilinearFormKernel(parameters)
  {
  }

  mfem::BilinearFormIntegrator * createMBFIntegrator() override
  {
    return new mfem::MixedScalarMassIntegrator;
  }
};

class TestOffDiagonalNonlinearKernel : public MFEMMixedBilinearFormKernel
{
public:
  static InputParameters validParams()
  {
    auto params = MFEMMixedBilinearFormKernel::validParams();
    params.addClassDescription(
        "Test-only MFEM mixed kernel with an off-diagonal nonlinear contribution.");
    return params;
  }

  TestOffDiagonalNonlinearKernel(const InputParameters & parameters)
    : MFEMMixedBilinearFormKernel(parameters)
  {
  }

  mfem::NonlinearFormIntegrator * createNLIntegrator() override
  {
    return new ZeroNonlinearIntegrator();
  }
};

class TestDiagonalNonlinearKernel : public MFEMKernel
{
public:
  static InputParameters validParams()
  {
    auto params = MFEMKernel::validParams();
    params.addClassDescription("Test-only MFEM kernel with a diagonal nonlinear contribution.");
    return params;
  }

  TestDiagonalNonlinearKernel(const InputParameters & parameters) : MFEMKernel(parameters) {}

  mfem::NonlinearFormIntegrator * createNLIntegrator() override
  {
    return new ZeroNonlinearIntegrator();
  }
};

class TestEquationSystem : public Moose::MFEM::EquationSystem
{
public:
  void initAndBuild(Moose::MFEM::GridFunctions & gridfunctions,
                    Moose::MFEM::ComplexGridFunctions & cmplx_gridfunctions,
                    mfem::AssemblyLevel assembly_level)
  {
    Init(gridfunctions, cmplx_gridfunctions, assembly_level);
    BuildEquationSystem();
  }

  void setAssemblyLevel(mfem::AssemblyLevel assembly_level) { _assembly_level = assembly_level; }
};
}

registerMooseObject("MooseUnitApp", TestOffDiagonalLinearKernel);
registerMooseObject("MooseUnitApp", TestOffDiagonalNonlinearKernel);
registerMooseObject("MooseUnitApp", TestDiagonalNonlinearKernel);

class MFEMKernelTest : public MFEMObjectUnitTest
{
public:
  MFEMKernelTest() : MFEMObjectUnitTest("MooseUnitApp")
  {
    // Register dummy (Par)GridFunctions for kernels to apply to
    auto pm = _mfem_mesh_ptr->getMFEMParMeshPtr().get();
    mfem::common::H1_FESpace fe(pm, 1);
    mfem::GridFunction gf(&fe);
    _mfem_problem->getProblemData().gridfunctions.Register(
        "test_variable_name", std::make_shared<mfem::ParGridFunction>(pm, &gf));
    _mfem_problem->getProblemData().gridfunctions.Register(
        "trial_variable_name", std::make_shared<mfem::ParGridFunction>(pm, &gf));
    // Time derivative kernels need a time derivative variable.
    _mfem_problem->getProblemData().time_derivative_map.addTimeDerivativeAssociation(
        "test_variable_name", "dtest_variable_name_dt");
  }

protected:
  template <typename T>
  std::shared_ptr<T>
  addSharedObject(const std::string & type, const std::string & name, InputParameters & params)
  {
    auto objects = _mfem_problem->addObject<T>(type, name, params);
    mooseAssert(objects.size() == 1, "Doesn't work with threading");
    return objects[0];
  }
};

/**
 * Test MFEMCurlCurlKernel creates an mfem::CurlCurlIntegrator successfully.
 */
TEST_F(MFEMKernelTest, MFEMCurlCurlKernel)
{
  // Construct kernel
  InputParameters kernel_params = _factory.getValidParams("MFEMCurlCurlKernel");
  kernel_params.set<VariableName>("variable") = "test_variable_name";
  kernel_params.set<MFEMScalarCoefficientName>("coefficient") = "2.0";
  MFEMCurlCurlKernel & kernel =
      addObject<MFEMCurlCurlKernel>("MFEMCurlCurlKernel", "kernel1", kernel_params);

  // Test MFEMKernel returns an integrator of the expected type
  auto integrator = dynamic_cast<mfem::CurlCurlIntegrator *>(kernel.createBFIntegrator());
  ASSERT_TRUE(integrator != nullptr);
  delete integrator;
}

/**
 * Test MFEMDiffusionKernel creates an mfem::DiffusionIntegrator successfully.
 */
TEST_F(MFEMKernelTest, MFEMDiffusionKernel)
{
  // Construct kernel
  InputParameters kernel_params = _factory.getValidParams("MFEMDiffusionKernel");
  kernel_params.set<VariableName>("variable") = "test_variable_name";
  kernel_params.set<MFEMScalarCoefficientName>("coefficient") = "2.0";
  kernel_params.set<std::vector<SubdomainName>>("block") = {"2"};
  MFEMDiffusionKernel & kernel =
      addObject<MFEMDiffusionKernel>("MFEMDiffusionKernel", "kernel1", kernel_params);
  // Test MFEMKernel marker array has been constructed as expected
  ASSERT_EQ(kernel.getSubdomainMarkers(), mfem::Array<int>({0, 1}));
  // Test MFEMKernel returns an integrator of the expected type
  auto integrator = dynamic_cast<mfem::DiffusionIntegrator *>(kernel.createBFIntegrator());
  ASSERT_NE(integrator, nullptr);
  delete integrator;
}

/**
 * Test MFEMDiffusionKernel creates an mfem::DiffusionIntegrator successfully.
 */
TEST_F(MFEMKernelTest, MFEMDivDivKernel)
{
  // Construct kernel
  InputParameters kernel_params = _factory.getValidParams("MFEMDivDivKernel");
  kernel_params.set<VariableName>("variable") = "test_variable_name";
  kernel_params.set<MFEMScalarCoefficientName>("coefficient") = "2.0";
  auto & kernel = addObject<MFEMDivDivKernel>("MFEMDivDivKernel", "kernel1", kernel_params);

  // Test MFEMKernel returns an integrator of the expected type
  auto integrator = dynamic_cast<mfem::DivDivIntegrator *>(kernel.createBFIntegrator());
  ASSERT_NE(integrator, nullptr);
  delete integrator;
}

/**
 * Test MFEMLinearElasticityKernel creates an mfem::ElasticityIntegrator successfully.
 */
TEST_F(MFEMKernelTest, MFEMLinearElasticityKernel)
{
  // Construct kernel
  InputParameters kernel_params = _factory.getValidParams("MFEMLinearElasticityKernel");
  kernel_params.set<VariableName>("variable") = "test_variable_name";
  kernel_params.set<MFEMScalarCoefficientName>("lambda") = "2.0";
  kernel_params.set<MFEMScalarCoefficientName>("mu") = "3.0";
  MFEMLinearElasticityKernel & kernel =
      addObject<MFEMLinearElasticityKernel>("MFEMLinearElasticityKernel", "kernel1", kernel_params);

  // Test MFEMKernel returns an integrator of the expected type
  auto integrator = dynamic_cast<mfem::ElasticityIntegrator *>(kernel.createBFIntegrator());
  ASSERT_NE(integrator, nullptr);
  delete integrator;
}

/**
 * Test MFEMMixedVectorGradientKernel creates an mfem::MixedVectorGradientIntegrator successfully.
 */
TEST_F(MFEMKernelTest, MFEMMixedVectorGradientKernel)
{
  // Construct kernel
  InputParameters kernel_params = _factory.getValidParams("MFEMMixedVectorGradientKernel");
  kernel_params.set<VariableName>("variable") = "test_variable_name";
  kernel_params.set<MFEMScalarCoefficientName>("coefficient") = "2.0";
  MFEMMixedVectorGradientKernel & kernel = addObject<MFEMMixedVectorGradientKernel>(
      "MFEMMixedVectorGradientKernel", "kernel1", kernel_params);

  // Test MFEMKernel returns an integrator of the expected type
  auto integrator =
      dynamic_cast<mfem::MixedVectorGradientIntegrator *>(kernel.createBFIntegrator());
  ASSERT_NE(integrator, nullptr);
  delete integrator;
}

/**
 * Test MFEMVectorDomainLFKernel creates an mfem::VectorDomainLFIntegrator successfully.
 */
TEST_F(MFEMKernelTest, MFEMVectorDomainLFKernel)
{
  mfem::Vector expected1({2.0, 1.0, 0.0});

  // Construct kernel
  InputParameters kernel_params = _factory.getValidParams("MFEMVectorDomainLFKernel");
  kernel_params.set<VariableName>("variable") = "test_variable_name";
  kernel_params.set<MFEMVectorCoefficientName>("vector_coefficient") =
      std::to_string(expected1[0]) + " " + std::to_string(expected1[1]) + " " +
      std::to_string(expected1[2]);
  MFEMVectorDomainLFKernel & kernel =
      addObject<MFEMVectorDomainLFKernel>("MFEMVectorDomainLFKernel", "kernel1", kernel_params);

  // Test MFEMKernel returns an integrator of the expected type
  auto integrator = dynamic_cast<mfem::VectorDomainLFIntegrator *>(kernel.createLFIntegrator());
  ASSERT_NE(integrator, nullptr);
  delete integrator;
}

/**
 * Test MFEMVectorFEDomainLFKernel creates an mfem::VectorFEDomainLFIntegrator successfully.
 */
TEST_F(MFEMKernelTest, MFEMVectorFEDomainLFKernel)
{
  // Construct kernel
  InputParameters kernel_params = _factory.getValidParams("MFEMVectorFEDomainLFKernel");
  kernel_params.set<VariableName>("variable") = "test_variable_name";
  kernel_params.set<MFEMVectorCoefficientName>("vector_coefficient") = "1. 2. 3.";
  MFEMVectorFEDomainLFKernel & kernel =
      addObject<MFEMVectorFEDomainLFKernel>("MFEMVectorFEDomainLFKernel", "kernel1", kernel_params);

  // Test MFEMKernel returns an integrator of the expected type
  auto integrator = dynamic_cast<mfem::VectorFEDomainLFIntegrator *>(kernel.createLFIntegrator());
  ASSERT_NE(integrator, nullptr);
  delete integrator;
}

/**
 * Test MFEMVectorFEMassKernel creates an mfem::VectorFEMassIntegrator successfully.
 */
TEST_F(MFEMKernelTest, MFEMVectorFEMassKernel)
{
  // Construct kernel
  InputParameters kernel_params = _factory.getValidParams("MFEMVectorFEMassKernel");
  kernel_params.set<VariableName>("variable") = "test_variable_name";
  kernel_params.set<MFEMScalarCoefficientName>("coefficient") = "2.0";
  MFEMVectorFEMassKernel & kernel =
      addObject<MFEMVectorFEMassKernel>("MFEMVectorFEMassKernel", "kernel1", kernel_params);

  // Test MFEMKernel returns an integrator of the expected type
  auto integrator = dynamic_cast<mfem::VectorFEMassIntegrator *>(kernel.createBFIntegrator());
  ASSERT_NE(integrator, nullptr);
  delete integrator;
}

/**
 * Test MFEMVectorFEWeakDivergenceKernel creates an mfem::VectorFEWeakDivergenceIntegrator
 * successfully.
 */
TEST_F(MFEMKernelTest, MFEMVectorFEWeakDivergenceKernel)
{
  // Construct kernel
  InputParameters kernel_params = _factory.getValidParams("MFEMVectorFEWeakDivergenceKernel");
  kernel_params.set<VariableName>("variable") = "test_variable_name";
  kernel_params.set<MFEMScalarCoefficientName>("coefficient") = "2.0";
  MFEMVectorFEWeakDivergenceKernel & kernel = addObject<MFEMVectorFEWeakDivergenceKernel>(
      "MFEMVectorFEWeakDivergenceKernel", "kernel1", kernel_params);

  // Test MFEMKernel returns an integrator of the expected type
  auto integrator =
      dynamic_cast<mfem::VectorFEWeakDivergenceIntegrator *>(kernel.createBFIntegrator());
  ASSERT_NE(integrator, nullptr);
  delete integrator;
}

/**
 * Test MFEMMixedScalarCurlKernel creates an mfem::MixedScalarCurlIntegrator successfully.
 */
TEST_F(MFEMKernelTest, MFEMMixedScalarCurlKernel)
{
  // Construct kernel
  InputParameters kernel_params = _factory.getValidParams("MFEMMixedScalarCurlKernel");
  kernel_params.set<VariableName>("variable") = "test_variable_name";
  kernel_params.set<VariableName>("trial_variable") = "trial_variable_name";
  kernel_params.set<MFEMScalarCoefficientName>("coefficient") = "2.0";
  MFEMMixedScalarCurlKernel & kernel =
      addObject<MFEMMixedScalarCurlKernel>("MFEMMixedScalarCurlKernel", "kernel1", kernel_params);

  // Test the trial variable name is different from the test variable name
  const std::string trial_name = kernel.getTrialVariableName();
  EXPECT_NE(trial_name, kernel.getTestVariableName());
  EXPECT_EQ(trial_name, "trial_variable_name");

  // Test MFEMKernel returns an integrator of the expected type
  auto integrator = dynamic_cast<mfem::MixedScalarCurlIntegrator *>(kernel.createBFIntegrator());
  ASSERT_NE(integrator, nullptr);
  delete integrator;
}

/**
 * Test supported kernels accept diagonal coefficients.
 */
TEST_F(MFEMKernelTest, DiagonalCoefficients)
{
  for (const auto & type : {"MFEMCurlCurlKernel",
                            "MFEMDiffusionKernel",
                            "MFEMMixedGradGradKernel",
                            "MFEMMixedVectorWeakDivergenceKernel",
                            "MFEMMixedVectorGradientKernel",
                            "MFEMMixedVectorMassKernel",
                            "MFEMTimeDerivativeVectorFEMassKernel",
                            "MFEMTimeDerivativeVectorMassKernel",
                            "MFEMVectorFEMassKernel",
                            "MFEMVectorMassKernel"})
  {
    InputParameters kernel_params = _factory.getValidParams(type);
    // set() would silently add an undeclared parameter that the kernel then ignores
    ASSERT_TRUE(kernel_params.have_parameter<MFEMVectorCoefficientName>("diagonal_coefficient"))
        << type;
    kernel_params.set<VariableName>("variable") = "test_variable_name";
    kernel_params.set<MFEMVectorCoefficientName>("diagonal_coefficient") = "1. 2. 3.";
    auto & kernel = addObject<MFEMKernel>(type, type, kernel_params);
    auto integrator = std::unique_ptr<mfem::BilinearFormIntegrator>(kernel.createBFIntegrator());
    ASSERT_NE(integrator.get(), nullptr);
  }
}

/**
 * Test supported kernels accept matrix coefficients.
 */
TEST_F(MFEMKernelTest, MatrixCoefficients)
{
  for (const auto & type : {"MFEMCurlCurlKernel",
                            "MFEMDGDiffusionKernel",
                            "MFEMDiffusionKernel",
                            "MFEMMixedGradGradKernel",
                            "MFEMMixedVectorWeakDivergenceKernel",
                            "MFEMMixedVectorGradientKernel",
                            "MFEMMixedVectorMassKernel",
                            "MFEMTimeDerivativeVectorFEMassKernel",
                            "MFEMTimeDerivativeVectorMassKernel",
                            "MFEMVectorFEMassKernel",
                            "MFEMVectorMassKernel"})
  {
    InputParameters kernel_params = _factory.getValidParams(type);
    // set() would silently add an undeclared parameter that the kernel then ignores
    ASSERT_TRUE(kernel_params.have_parameter<MFEMMatrixCoefficientName>("matrix_coefficient"))
        << type;
    kernel_params.set<VariableName>("variable") = "test_variable_name";
    kernel_params.set<MFEMMatrixCoefficientName>("matrix_coefficient") = "1 2 3; 2 5 0; 3 0 10";
    auto & kernel = addObject<MFEMKernel>(type, type, kernel_params);
    auto integrator = std::unique_ptr<mfem::BilinearFormIntegrator>(kernel.createBFIntegrator());
    ASSERT_NE(integrator.get(), nullptr);
  }
}

TEST_F(MFEMKernelTest, DGDiffusionConflictingCoefficientsAreRejected)
{
  auto params = _factory.getValidParams("MFEMDGDiffusionKernel");
  params.set<VariableName>("variable") = "test_variable_name";
  params.set<MFEMScalarCoefficientName>("coefficient") = "2.0";
  params.set<MFEMMatrixCoefficientName>("matrix_coefficient") = "1 0 0; 0 1 0; 0 0 1";

  try
  {
    addObject<MFEMDGDiffusionKernel>("MFEMDGDiffusionKernel", "kernel", params);
    FAIL() << "Expected conflicting coefficients to be rejected";
  }
  catch (const std::runtime_error & error)
  {
    EXPECT_NE(std::string(error.what())
                  .find("Specify only one of 'coefficient' and 'matrix_coefficient'"),
              std::string::npos);
  }
}

TEST_F(MFEMKernelTest, RejectsOffDiagonalNonlinearKernelWhenBuildingEquationSystem)
{
  InputParameters diag_test_params = _factory.getValidParams("MFEMDiffusionKernel");
  diag_test_params.set<VariableName>("variable") = "test_variable_name";

  InputParameters nonlinear_params = _factory.getValidParams("TestOffDiagonalNonlinearKernel");
  nonlinear_params.set<VariableName>("variable") = "test_variable_name";
  nonlinear_params.set<VariableName>("trial_variable") = "trial_variable_name";

  auto diag_test =
      addSharedObject<MFEMDiffusionKernel>("MFEMDiffusionKernel", "diag_test", diag_test_params);
  auto nonlinear = addSharedObject<TestOffDiagonalNonlinearKernel>(
      "TestOffDiagonalNonlinearKernel", "nonlinear_offdiag", nonlinear_params);

  TestEquationSystem eqn_system;
  eqn_system.AddKernel(diag_test);
  eqn_system.AddKernel(nonlinear);
  eqn_system.SetGradientRequired(true);

  try
  {
    eqn_system.initAndBuild(_mfem_problem->getProblemData().gridfunctions,
                            _mfem_problem->getProblemData().cmplx_gridfunctions,
                            mfem::AssemblyLevel::LEGACY);
    FAIL() << "Expected off-diagonal nonlinear MFEM kernel to be rejected";
  }
  catch (const std::runtime_error & error)
  {
    const std::string message(error.what());
    EXPECT_TRUE(message.find("off-diagonal MFEM nonlinear domain integrators") !=
                std::string::npos);
    EXPECT_TRUE(message.find("requires a gradient") != std::string::npos);
  }
}

TEST_F(MFEMKernelTest, AcceptsLinearOffDiagonalKernelWhenBuildingEquationSystem)
{
  InputParameters diag_test_params = _factory.getValidParams("MFEMDiffusionKernel");
  diag_test_params.set<VariableName>("variable") = "test_variable_name";

  InputParameters diag_trial_params = _factory.getValidParams("MFEMDiffusionKernel");
  diag_trial_params.set<VariableName>("variable") = "trial_variable_name";

  InputParameters linear_params = _factory.getValidParams("TestOffDiagonalLinearKernel");
  linear_params.set<VariableName>("variable") = "test_variable_name";
  linear_params.set<VariableName>("trial_variable") = "trial_variable_name";

  auto diag_test =
      addSharedObject<MFEMDiffusionKernel>("MFEMDiffusionKernel", "diag_test", diag_test_params);
  auto diag_trial =
      addSharedObject<MFEMDiffusionKernel>("MFEMDiffusionKernel", "diag_trial", diag_trial_params);
  auto linear = addSharedObject<TestOffDiagonalLinearKernel>(
      "TestOffDiagonalLinearKernel", "linear_offdiag", linear_params);

  TestEquationSystem eqn_system;
  eqn_system.AddKernel(diag_test);
  // Keep a diagonal contribution on the trial variable so this exercises the supported mixed
  // 2x2 system path rather than a case where trial_variable_name is only an eliminated coupling.
  eqn_system.AddKernel(diag_trial);
  eqn_system.AddKernel(linear);

  EXPECT_NO_THROW(eqn_system.initAndBuild(_mfem_problem->getProblemData().gridfunctions,
                                          _mfem_problem->getProblemData().cmplx_gridfunctions,
                                          mfem::AssemblyLevel::LEGACY));
}

TEST_F(MFEMKernelTest, RejectsGetGradientForModernAssemblyWhenGradientIsRequired)
{
  InputParameters linear_params = _factory.getValidParams("MFEMDiffusionKernel");
  linear_params.set<VariableName>("variable") = "test_variable_name";

  InputParameters nonlinear_params = _factory.getValidParams("TestDiagonalNonlinearKernel");
  nonlinear_params.set<VariableName>("variable") = "test_variable_name";

  auto linear =
      addSharedObject<MFEMDiffusionKernel>("MFEMDiffusionKernel", "diag_linear", linear_params);
  auto nonlinear = addSharedObject<TestDiagonalNonlinearKernel>(
      "TestDiagonalNonlinearKernel", "diag_nonlinear", nonlinear_params);

  TestEquationSystem eqn_system;
  eqn_system.AddKernel(linear);
  eqn_system.AddKernel(nonlinear);
  eqn_system.SetGradientRequired(true);
  eqn_system.initAndBuild(_mfem_problem->getProblemData().gridfunctions,
                          _mfem_problem->getProblemData().cmplx_gridfunctions,
                          mfem::AssemblyLevel::LEGACY);
  eqn_system.setAssemblyLevel(mfem::AssemblyLevel::FULL);

  // The GetGradient() guard fires before the vector argument is accessed, so a
  // default-constructed (empty) vector is sufficient to reach it. Skipping
  // FormSystem avoids putting _h_blocks and _linear_operator into the
  // mixed-level state that caused teardown failures in earlier iterations of
  // this test, allowing eqn_system to be stack-allocated and destroyed normally.
  const mfem::Vector dummy;
  try
  {
    eqn_system.GetGradient(dummy);
    FAIL() << "Expected GetGradient to reject modern assembly when a gradient is required";
  }
  catch (const std::runtime_error & error)
  {
    const std::string message(error.what());
    EXPECT_TRUE(message.find("require GetGradient()") != std::string::npos);
    EXPECT_TRUE(message.find("require legacy or partial assembly") != std::string::npos);
  }
}
/**
 * Test MFEMMixedGradGradKernel creates an mfem::MixedGradGradIntegrator successfully.
 */
TEST_F(MFEMKernelTest, MFEMMixedGradGradKernel)
{
  // Construct kernel
  InputParameters kernel_params = _factory.getValidParams("MFEMMixedGradGradKernel");
  kernel_params.set<VariableName>("variable") = "test_variable_name";
  kernel_params.set<VariableName>("trial_variable") = "trial_variable_name";
  kernel_params.set<MFEMScalarCoefficientName>("coefficient") = "2.0";
  MFEMMixedGradGradKernel & kernel =
      addObject<MFEMMixedGradGradKernel>("MFEMMixedGradGradKernel", "kernel1", kernel_params);

  // Test the trial variable name is different from the test variable name
  const std::string trial_name = kernel.getTrialVariableName();
  EXPECT_NE(trial_name, kernel.getTestVariableName());
  EXPECT_EQ(trial_name, "trial_variable_name");

  // Test MFEMKernel returns an integrator of the expected type
  auto integrator = dynamic_cast<mfem::MixedGradGradIntegrator *>(kernel.createBFIntegrator());
  ASSERT_NE(integrator, nullptr);
  delete integrator;
}

/**
 * Test MFEMMixedScalarWeakCurlKernel creates an mfem::MixedScalarWeakCurlIntegrator successfully.
 */
TEST_F(MFEMKernelTest, MFEMMixedScalarWeakCurlKernel)
{
  // Construct kernel
  InputParameters kernel_params = _factory.getValidParams("MFEMMixedScalarWeakCurlKernel");
  kernel_params.set<VariableName>("variable") = "test_variable_name";
  kernel_params.set<VariableName>("trial_variable") = "trial_variable_name";
  kernel_params.set<MFEMScalarCoefficientName>("coefficient") = "2.0";
  MFEMMixedScalarWeakCurlKernel & kernel = addObject<MFEMMixedScalarWeakCurlKernel>(
      "MFEMMixedScalarWeakCurlKernel", "kernel1", kernel_params);

  // Test the trial variable name is different from the test variable name
  const std::string trial_name = kernel.getTrialVariableName();
  EXPECT_NE(trial_name, kernel.getTestVariableName());
  EXPECT_EQ(trial_name, "trial_variable_name");

  // Test MFEMKernel returns an integrator of the expected type
  auto integrator =
      dynamic_cast<mfem::MixedScalarWeakCurlIntegrator *>(kernel.createBFIntegrator());
  ASSERT_NE(integrator, nullptr);
  delete integrator;
}

/**
 * Test MFEMMixedVectorMassKernel creates an mfem::MixedVectorMassIntegrator successfully.
 */
TEST_F(MFEMKernelTest, MFEMMixedVectorMassKernel)
{
  // Construct kernel
  InputParameters kernel_params = _factory.getValidParams("MFEMMixedVectorMassKernel");
  kernel_params.set<VariableName>("variable") = "test_variable_name";
  kernel_params.set<VariableName>("trial_variable") = "trial_variable_name";
  kernel_params.set<MFEMScalarCoefficientName>("coefficient") = "2.0";
  MFEMMixedVectorMassKernel & kernel =
      addObject<MFEMMixedVectorMassKernel>("MFEMMixedVectorMassKernel", "kernel1", kernel_params);

  // Test the trial variable name is different from the test variable name
  const std::string trial_name = kernel.getTrialVariableName();
  EXPECT_NE(trial_name, kernel.getTestVariableName());
  EXPECT_EQ(trial_name, "trial_variable_name");

  // Test MFEMKernel returns an integrator of the expected type
  auto integrator = dynamic_cast<mfem::MixedVectorMassIntegrator *>(kernel.createBFIntegrator());
  ASSERT_NE(integrator, nullptr);
  delete integrator;
}

/**
 * Test MFEMMixedVectorWeakDivergenceKernel creates an mfem::MixedVectorWeakDivergenceIntegrator
 * successfully.
 */
TEST_F(MFEMKernelTest, MFEMMixedVectorWeakDivergenceKernel)
{
  // Construct kernel
  InputParameters kernel_params = _factory.getValidParams("MFEMMixedVectorWeakDivergenceKernel");
  kernel_params.set<VariableName>("variable") = "test_variable_name";
  kernel_params.set<VariableName>("trial_variable") = "trial_variable_name";
  kernel_params.set<MFEMScalarCoefficientName>("coefficient") = "2.0";
  MFEMMixedVectorWeakDivergenceKernel & kernel = addObject<MFEMMixedVectorWeakDivergenceKernel>(
      "MFEMMixedVectorWeakDivergenceKernel", "kernel1", kernel_params);

  // Test the trial variable name is different from the test variable name
  const std::string trial_name = kernel.getTrialVariableName();
  EXPECT_NE(trial_name, kernel.getTestVariableName());
  EXPECT_EQ(trial_name, "trial_variable_name");

  // Test MFEMKernel returns an integrator of the expected type
  auto integrator =
      dynamic_cast<mfem::MixedVectorWeakDivergenceIntegrator *>(kernel.createBFIntegrator());
  ASSERT_NE(integrator, nullptr);
  delete integrator;
}

#endif
