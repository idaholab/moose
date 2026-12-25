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
#include "MFEML2Error.h"
#include "MFEMVectorL2Error.h"
#include "MFEMComplexVectorPeriodAveragedPostprocessor.h"

class MFEMPostprocessorTest : public MFEMObjectUnitTest
{
public:
  mfem::GridFunction *_scalar_var, *_vector_var;
  MFEMPostprocessorTest() : MFEMObjectUnitTest("MooseUnitApp")
  {
    InputParameters func_params = _factory.getValidParams("ParsedFunction");
    func_params.set<std::string>("expression") = "1";
    _mfem_problem->addFunction("ParsedFunction", "scalar_ones", func_params);
    _mfem_problem->getFunction("scalar_ones").initialSetup();
    InputParameters vecfunc_params = _factory.getValidParams("ParsedVectorFunction");
    vecfunc_params.set<std::string>("expression_x") = "1";
    vecfunc_params.set<std::string>("expression_y") = "1";
    vecfunc_params.set<std::string>("expression_z") = "1";
    _mfem_problem->addFunction("ParsedVectorFunction", "vector_ones", vecfunc_params);
    _mfem_problem->getFunction("vector_ones").initialSetup();
    InputParameters H1FE_params = _factory.getValidParams("MFEMScalarFESpace");
    H1FE_params.set<MooseEnum>("fec_type") = "H1";
    _mfem_problem->addFESpace("MFEMScalarFESpace", "H1_scalar", H1FE_params);
    InputParameters NDFE_params = _factory.getValidParams("MFEMVectorFESpace");
    NDFE_params.set<MooseEnum>("fec_type") = "ND";
    _mfem_problem->addFESpace("MFEMVectorFESpace", "ND_vector", NDFE_params);
    InputParameters scalar_params = _factory.getValidParams("MFEMVariable");
    scalar_params.set<MFEMFESpaceName>("fespace") = "H1_scalar";
    _mfem_problem->addVariable("MFEMVariable", "scalar_var", scalar_params);
    _scalar_var = _mfem_problem->getProblemData().gridfunctions.Get("scalar_var");
    InputParameters vector_params = _factory.getValidParams("MFEMVariable");
    vector_params.set<MFEMFESpaceName>("fespace") = "ND_vector";
    _mfem_problem->addVariable("MFEMVariable", "vector_var", vector_params);
    _vector_var = _mfem_problem->getProblemData().gridfunctions.Get("vector_var");
  }
};

/**
 * Test MFEML2Error can be constructed and returns the expected results when applied.
 */
TEST_F(MFEMPostprocessorTest, MFEML2Error)
{
  InputParameters pp_params = _factory.getValidParams("MFEML2Error");
  pp_params.set<MFEMScalarCoefficientName>("function") = "scalar_ones";
  pp_params.set<VariableName>("variable") = "scalar_var";
  auto & l2_pp = addObject<MFEML2Error>("MFEML2Error", "ppl2", pp_params);

  mfem::ConstantCoefficient twos(2.);
  _scalar_var->ProjectCoefficient(twos);
  EXPECT_GT(l2_pp.getValue(), 1.);

  _scalar_var->ProjectCoefficient(
      _mfem_problem->getCoefficients().getScalarCoefficient("scalar_ones"));
  EXPECT_LT(l2_pp.getValue(), 1e-12);
}

/**
 * Test a corresponding coefficient has been created for MFEML2Error.
 */
TEST_F(MFEMPostprocessorTest, MFEML2ErrorCoefficient)
{
  InputParameters pp_params = _factory.getValidParams("MFEML2Error");
  pp_params.set<MFEMScalarCoefficientName>("function") = "scalar_ones";
  pp_params.set<VariableName>("variable") = "scalar_var";
  _mfem_problem->addPostprocessor("MFEML2Error", "ppl2", pp_params);
  auto & l2_pp = _mfem_problem->getPostprocessorObjectByName("ppl2");
  auto & l2_pp_as_coef = _mfem_problem->getCoefficients().getScalarCoefficient("ppl2");

  mfem::ConstantCoefficient twos(2.);
  _scalar_var->ProjectCoefficient(twos);
  _mfem_problem->executeMFEMObjects(EXEC_TIMESTEP_END);
  const auto l2_pp_value = l2_pp.getCurrentValue();

  // Compute domain volume
  mfem::ConstantCoefficient one(1.0);
  mfem::LinearForm volume_form(_scalar_var->FESpace());
  volume_form.AddDomainIntegrator(new mfem::DomainLFIntegrator(one));
  volume_form.Assemble();
  mfem::Vector ones(volume_form.Size());
  ones = 1.0;
  const auto volume = volume_form * ones;
  using std::sqrt;
  EXPECT_NEAR(l2_pp_value, sqrt(volume), TOLERANCE * TOLERANCE);

  mfem::IsoparametricTransformation fe_transform;
  mfem::IntegrationPoint point;
  point.Init(2);
  point.Set2(0., 0.);
  fe_transform.SetIdentityTransformation(mfem::Geometry::SQUARE);

  EXPECT_EQ(l2_pp_as_coef.Eval(fe_transform, point), l2_pp_value);
}

/**
 * Test MFEMVectorL2Error can be constructed and returns the expected results when applied.
 */
TEST_F(MFEMPostprocessorTest, MFEMVectorL2Error)
{
  InputParameters pp_params = _factory.getValidParams("MFEMVectorL2Error");
  pp_params.set<MFEMVectorCoefficientName>("function") = "vector_ones";
  pp_params.set<VariableName>("variable") = "vector_var";
  auto & l2_pp = addObject<MFEMVectorL2Error>("MFEMVectorL2Error", "ppl2", pp_params);

  mfem::VectorConstantCoefficient twos(mfem::Vector({2., 2., 2.}));
  _vector_var->ProjectCoefficient(twos);
  EXPECT_GT(l2_pp.getValue(), 1.);

  _vector_var->ProjectCoefficient(
      _mfem_problem->getCoefficients().getVectorCoefficient("vector_ones"));
  EXPECT_LT(l2_pp.getValue(), 1e-12);
}

/**
 * Test MFEMComplexVectorPeriodAveragedPostprocessor returns the expected result after mesh
 * refinement has changed the size of both the complex variable and the L2 space that the
 * postprocessor builds for itself.
 */
TEST_F(MFEMPostprocessorTest, MFEMComplexVectorPeriodAveragedPostprocessorRefinement)
{
  InputParameters complex_params = _factory.getValidParams("MFEMComplexVariable");
  complex_params.set<MFEMFESpaceName>("fespace") = "ND_vector";
  _mfem_problem->addAuxVariable("MFEMComplexVariable", "complex_var", complex_params);
  auto & complex_var = *_mfem_problem->getComplexGridFunction("complex_var");

  InputParameters pp_params =
      _factory.getValidParams("MFEMComplexVectorPeriodAveragedPostprocessor");
  pp_params.set<VariableName>("primal_variable") = "complex_var";
  pp_params.set<VariableName>("dual_variable") = "complex_var";
  auto & pp = addObject<MFEMComplexVectorPeriodAveragedPostprocessor>(
      "MFEMComplexVectorPeriodAveragedPostprocessor", "pp", pp_params);

  // A constant field E is in the ND space on any mesh, so the integral of (|Re E|^2 + |Im E|^2) / 2
  // over the beam, of volume 8, is (1 + 4) / 2 * 8 = 20 both before and after refinement
  mfem::VectorConstantCoefficient real_part(mfem::Vector({1., 0., 0.}));
  mfem::VectorConstantCoefficient imag_part(mfem::Vector({0., 2., 0.}));
  complex_var.ProjectCoefficient(real_part, imag_part);
  pp.execute();
  EXPECT_NEAR(pp.getValue(), 20., 1e-10);

  // Refine the mesh and update the FE spaces and variables, as MFEMRefinementMarker::hRefine does
  const auto old_size = complex_var.ParFESpace()->GetVSize();
  _mfem_mesh_ptr->getMFEMParMesh().UniformRefinement();
  _mfem_problem->updateFESpaces();
  _mfem_problem->updateGridFunctions();
  ASSERT_GT(complex_var.ParFESpace()->GetVSize(), old_size);
  ASSERT_EQ(complex_var.real().Size(), complex_var.ParFESpace()->GetVSize());

  pp.execute();
  EXPECT_NEAR(pp.getValue(), 20., 1e-10);
}

#endif
