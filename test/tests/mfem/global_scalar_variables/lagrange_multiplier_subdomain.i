# Poisson problem on the unit square with u = 1 on the boundary and a Lagrange multiplier lambda
# prescribing the integral of u over the subdomain R = {x > 1/2}, block 2:
#   (grad u, grad v) + lambda (1, v)_R = (f, v),  (u, 1)_R = 1 / 2 + 1 / 72.
# With f = 2 [x (1 - x) + y (1 - y)] + 5 on R and 2 [x (1 - x) + y (1 - y)] elsewhere, the solution
# is u = 1 + x (1 - x) y (1 - y) and lambda = 5. This u lies in the finite element space and the
# subdomain is resolved by the mesh, so the discrete solution is exact.

[Mesh]
  type = MFEMFileMesh
  file = two_block_square.mesh
  uniform_refine = 2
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
    expression = '2 * (x * (1 - x) + y * (1 - y))'
  []
  [subdomain_integral]
    type = ParsedFunction
    expression = '1 / 2 + 1 / 72'
  []
[]

[BCs]
  [boundary]
    type = MFEMScalarDirichletBC
    variable = u
    boundary = '1 2 3 4'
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
  [subdomain_source]
    type = MFEMDomainLFKernel
    variable = u
    coefficient = 5
    block = 2
  []
  [multiplier]
    type = MFEMGlobalScalarCouplingKernel
    variable = u
    trial_variable = lambda
    block = 2
    [LinearForm]
      type = MFEMDomainLFKernel
    []
  []
  [constraint]
    type = MFEMGlobalScalarCouplingKernel
    variable = lambda
    trial_variable = u
    block = 2
    [LinearForm]
      type = MFEMDomainLFKernel
    []
  []
[]

[ScalarKernels]
  [prescribed_integral]
    type = MFEMGlobalScalarSourceKernel
    variable = lambda
    coefficient = subdomain_integral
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
