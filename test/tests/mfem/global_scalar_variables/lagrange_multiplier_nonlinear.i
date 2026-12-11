# Nonlinear diffusion problem on the unit square with u = 1 + x on the boundary and a Lagrange
# multiplier lambda prescribing the mean of u, solved with Newton's method:
#   (u grad u, grad v) + lambda (1, v) = (4, v),  (u, 1) = 3 / 2.
# Since -div(u grad u) = -1 for u = 1 + x, the solution is u = 1 + x and lambda = 5. This u lies
# in the finite element space, so the discrete solution is exact.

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
    fec_order = FIRST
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

[ICs]
  [u_ic]
    type = MFEMScalarIC
    variable = u
    coefficient = 1
  []
[]

[Functions]
  [exact]
    type = ParsedFunction
    expression = '1 + x'
  []
  [mean]
    type = ParsedFunction
    expression = '3 / 2'
  []
[]

[BCs]
  [boundary]
    type = MFEMScalarDirichletBC
    variable = u
    boundary = 'bottom right top left'
    coefficient = exact
  []
[]

[Kernels]
  [diffusion]
    type = MFEMNLDiffusionKernel
    variable = u
    k_coefficient = u
    dk_du_coefficient = 1
  []
  [source]
    type = MFEMDomainLFKernel
    variable = u
    coefficient = 4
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
  [newton]
    type = MFEMNewtonNonlinearSolver
    max_its = 20
    # Tight tolerances, as the discrete solution is exact up to the nonlinear solve
    abs_tol = 1e-12
    rel_tol = 1e-12
    print_level = 1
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
