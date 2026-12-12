# Poisson problem on the unit square with u = 1 on the boundary and a Lagrange multiplier lambda
# prescribing the mean of u:
#   (grad u, grad v) + lambda (1, v) = (f, v),  (u, 1) = 1 + 1 / 36.
# With f = 2 [x (1 - x) + y (1 - y)] + 5, the solution is u = 1 + x (1 - x) y (1 - y) and
# lambda = 5. This u lies in the finite element space, so the discrete solution is exact. The
# nonzero essential boundary condition is eliminated from the constraint row.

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
    expression = '1 + x * (1 - x) * y * (1 - y)'
  []
  [forcing]
    type = ParsedFunction
    expression = '2 * (x * (1 - x) + y * (1 - y)) + 5'
  []
  [mean]
    type = ParsedFunction
    expression = '1 + 1 / 36'
  []
[]

[BCs]
  [boundary]
    type = MFEMScalarDirichletBC
    variable = u
    boundary = 'bottom right top left'
    coefficient = 1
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
    coefficient = forcing
  []
  [multiplier]
    type = MFEMGlobalScalarCouplingKernel
    variable = u
    trial_variable = lambda
    [LinearForm]
      type = MFEMDomainLFKernel
    []
  []
  [constraint]
    type = MFEMGlobalScalarCouplingKernel
    variable = lambda
    trial_variable = u
    [LinearForm]
      type = MFEMDomainLFKernel
    []
  []
[]

[ScalarKernels]
  [prescribed_mean]
    type = MFEMGlobalScalarSourceKernel
    variable = lambda
    coefficient = mean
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
