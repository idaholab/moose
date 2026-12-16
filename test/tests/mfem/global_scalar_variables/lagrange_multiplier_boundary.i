# Poisson problem on the unit square with u = 1 - 5 x + y (1 - y) on the bottom, top and left
# boundaries, and an unknown uniform flux through the right boundary R set by a Lagrange
# multiplier lambda prescribing the integral of u over R:
#   (grad u, grad v) + lambda (1, v)_R = (f, v),  (u, 1)_R = -4 + 1 / 6.
# With f = 2, the solution is u = 1 - 5 x + y (1 - y), whose normal derivative on R is -5, so
# lambda = 5. This u lies in the finite element space, so the discrete solution is exact.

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
  [H1FESpace]
    type = MFEMScalarFESpace
    fec_type = H1
    fec_order = SECOND
  []
[]

[Variables]
  [u]
    type = MFEMVariable
    fespace = H1FESpace
  []
  [lambda]
    type = MFEMGlobalScalarVariable
  []
[]

[Functions]
  [exact]
    type = ParsedFunction
    expression = '1 - 5 * x + y * (1 - y)'
  []
  [boundary_integral]
    type = ParsedFunction
    expression = '-4 + 1 / 6'
  []
[]

[BCs]
  [dirichlet]
    type = MFEMScalarDirichletBC
    variable = u
    boundary = 'bottom top left'
    coefficient = exact
  []
  [multiplier]
    type = MFEMGlobalScalarCouplingBC
    variable = u
    trial_variable = lambda
    boundary = right
    [LinearForm]
      type = MFEMBoundaryIntegratedBC
    []
  []
  [constraint]
    type = MFEMGlobalScalarCouplingBC
    variable = lambda
    trial_variable = u
    boundary = right
    [LinearForm]
      type = MFEMBoundaryIntegratedBC
    []
  []
[]

[Kernels]
  [diffusion]
    type = MFEMDiffusionKernel
    variable = u
  []
  [source]
    type = MFEMDomainLFKernel
    variable = u
    coefficient = 2
  []
[]

[ScalarKernels]
  [prescribed_integral]
    type = MFEMGlobalScalarSourceKernel
    variable = lambda
    coefficient = boundary_integral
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
    type = MFEML2Error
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
