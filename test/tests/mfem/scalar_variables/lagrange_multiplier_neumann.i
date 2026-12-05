# Poisson problem with natural boundary conditions on the unit square, made well posed by a
# Lagrange multiplier lambda enforcing zero mean:
#   (grad u, grad v) + lambda (1, v) = (f, v),  (u, 1) = 0.
# With f = 2 pi^2 cos(pi x) cos(pi y) + c, testing with v = 1 gives lambda = c, and
# u = cos(pi x) cos(pi y).

[Mesh]
  [gen]
    type = MFEMGeneratedMeshGenerator
    dim = 2
    nx = 8
    ny = 8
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
    family = SCALAR
    order = FIRST
  []
[]

[Functions]
  [exact]
    type = ParsedFunction
    expression = 'cos(pi * x) * cos(pi * y)'
  []
  [forcing]
    type = ParsedFunction
    expression = '2 * pi^2 * cos(pi * x) * cos(pi * y) + 3'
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
    type = MFEMDomainScalarCouplingKernel
    variable = u
    trial_variable = lambda
  []
  [constraint]
    type = MFEMDomainScalarCouplingKernel
    variable = lambda
    trial_variable = u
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
    type = MFEMScalarVariableValue
    variable = lambda
  []
[]

[Outputs]
  csv = true
[]
