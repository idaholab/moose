# H(div) problem -grad(div u) + u = f on the unit square, with the normal component of u set on the
# bottom, top and left boundaries, and an unknown uniform div u on the right boundary R set by a
# Lagrange multiplier lambda prescribing the flux of u through R:
#   (div u, div v) + (u, v) + lambda (1, v.n)_R = (f, v),  (1, u.n)_R = -4.
# With f = (1 - 5 x, 0), the solution is u = (1 - 5 x, 0), whose divergence is -5, so lambda = 5.
# This u lies in the lowest order Raviart-Thomas space, so the discrete solution is exact.

[Mesh]
  [gen]
    type = MFEMGeneratedMeshGenerator
    dim = 2
    nx = 4
    ny = 4
  []
[]

[Problem]
  type = MFEMProblem
[]

[FESpaces]
  [HDivFESpace]
    type = MFEMVectorFESpace
    fec_type = RT
    fec_order = CONSTANT
  []
[]

[Variables]
  [u]
    type = MFEMVariable
    fespace = HDivFESpace
  []
  [lambda]
    type = MFEMGlobalScalarVariable
  []
[]

[Functions]
  [exact]
    type = ParsedVectorFunction
    expression_x = '1 - 5 * x'
    expression_y = '0'
  []
[]

[BCs]
  [normal]
    type = MFEMVectorNormalDirichletBC
    variable = u
    boundary = 'bottom top left'
    vector_coefficient = exact
  []
  [multiplier]
    type = MFEMGlobalScalarCouplingBC
    variable = u
    trial_variable = lambda
    boundary = right
    [LinearForm]
      type = MFEMVectorFEBoundaryFluxIntegratedBC
    []
  []
  [constraint]
    type = MFEMGlobalScalarCouplingBC
    variable = lambda
    trial_variable = u
    boundary = right
    [LinearForm]
      type = MFEMVectorFEBoundaryFluxIntegratedBC
    []
  []
[]

[Kernels]
  [divdiv]
    type = MFEMDivDivKernel
    variable = u
  []
  [mass]
    type = MFEMVectorFEMassKernel
    variable = u
  []
  [source]
    type = MFEMVectorFEDomainLFKernel
    variable = u
    vector_coefficient = exact
  []
[]

[ScalarKernels]
  [prescribed_flux]
    type = MFEMGlobalScalarSourceKernel
    variable = lambda
    coefficient = -4
  []
[]

[Solvers]
  [direct]
    type = MFEMMUMPS
    print_level = 0
  []
[]

[Executioner]
  type = MFEMSteady
  device = cpu
[]

[Postprocessors]
  [u_error]
    type = MFEMVectorL2Error
    variable = u
    function = exact
  []
  [lambda]
    type = MFEMGlobalScalarVariableValue
    variable = lambda
  []
[]

[Outputs]
  # The solution is exact, so this shares its output file and gold with the other exact cases
  file_base = lagrange_multiplier_exact_out
  csv = true
[]
