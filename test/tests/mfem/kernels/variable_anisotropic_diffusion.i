# Solves the Poisson problem -Div(sigma Grad u) = 1, in 3D on a 2D surface,
# where the diffusion coefficient sigma is a non-symmetric 3x3 matrix.
# Based on MFEM Example 29, with a skew-symmetric (k^T = -k) xz coupling.

[Mesh]
  type = MFEMFileMesh
  file = ../mesh/crown.mesh
[]

[Problem]
  type = MFEMProblem
[]

[FESpaces]
  [H1FESpace]
    type = MFEMScalarFESpace
    fec_type = H1
    fec_order = 3
  []
[]

[Variables]
  [u]
    type = MFEMVariable
    fespace = H1FESpace
  []
[]

[BCs]
  [dirichlet]
    type = MFEMScalarDirichletBC
    variable = u
    coefficient = 0.0
  []
[]

[Kernels]
  [linear_form]
    type = MFEMDomainLFKernel
    variable = u
    coefficient = 1.0
  []
  [bilinear_form]
    type = MFEMDiffusionKernel
    variable = u
    matrix_coefficient = sigma
  []
[]

[Functions]
  [sigma]
    type = MFEMMatrixCoefficientFunction
    matrix = 'sigma_0_0  sigma_0_1  sigma_0_2;
              sigma_0_1  sigma_1_1        0.0;
              sigma_2_0        0.0  sigma_2_2'
  []
  [a]
    type = ParsedFunction
    expression = '17.0 - 2.0 * x * (1.0 + x)'
  []
  [sigma_0_0]
    type = ParsedFunction
    expression = '0.5 + x * x * (8.0 / a - 0.5)'
    symbol_names = 'a'
    symbol_values = 'a'
  []
  [sigma_0_1]
    type = ParsedFunction
    expression = 'x * y * (8.0 / a - 0.5)'
    symbol_names = 'a'
    symbol_values = 'a'
  []
  # Note that (0, 2) and (2, 0) differ. This gives us a non-symmetric matrix so
  # the test catches erroneous matrix transpositions.
  [sigma_0_2]
    type = ParsedFunction
    expression = '0.25 * (1 + y + z)'
  []
  [sigma_2_0]
    type = ParsedFunction
    expression = '-0.25 * (1 + y + z)'
  []
  [sigma_1_1]
    type = ParsedFunction
    expression = '0.5 * x * x + 8.0 * y * y / a'
    symbol_names = 'a'
    symbol_values = 'a'
  []
  [sigma_2_2]
    type = ParsedFunction
    expression = 'a / 32.0'
    symbol_names = 'a'
    symbol_values = 'a'
  []
[]

[Executioner]
  type = MFEMSteady
  device = cpu
[]

[Solvers]
  [main]
    type = MFEMGMRESSolver
    preconditioner = boomeramg
    # Matches tolerance in original MFEM problem.
    l_tol = 1e-12
    l_max_its = 2000
    use_initial_guess = false
  []
  [boomeramg]
    type = MFEMHypreBoomerAMG
  []
[]

[Postprocessors]
  [u_l2_norm]
    type = MFEML2Error
    variable = u
    function = 0
  []
  [u_average]
    type = MFEMElementAverageValue
    variable = u
  []
[]

[Outputs]
  [csv]
    type = CSV
    file_base = OutputData/VariableAnisotropicDiffusion
  []
[]
