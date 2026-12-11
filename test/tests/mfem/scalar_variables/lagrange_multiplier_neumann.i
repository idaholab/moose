# Poisson problem with natural boundary conditions on the unit square, made well posed by a
# Lagrange multiplier lambda enforcing zero mean, with coupling coefficient 2:
#   (grad u, grad v) + lambda (2, v) = (f, v),  (2, u) = 0.
# With f = 2 pi^2 cos(pi x) cos(pi y) + c and c = 3, testing with v = 1 gives lambda = c / 2, and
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
    type = MFEMGlobalScalarCouplingKernel
    variable = u
    trial_variable = lambda
    [LinearForm]
      type = MFEMDomainLFKernel
      coefficient = 2
    []
  []
  [constraint]
    type = MFEMGlobalScalarCouplingKernel
    variable = lambda
    trial_variable = u
    [LinearForm]
      type = MFEMDomainLFKernel
      coefficient = 2
    []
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
  csv = true
[]
