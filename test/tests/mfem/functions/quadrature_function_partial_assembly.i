!include parsed_function_source.i

# Use a quadrature function as the coefficient of a partially assembled bilinear form. Partial
# assembly reads the coefficient through mfem::CoefficientVector rather than through Eval, so the
# stored values must be projected before the operator is set up.

[Functions]
  [diffusivity]
    type = MFEMParsedFunction
    expression = '1 + r'
    symbol_names = 'r'
    symbol_values = 'r'
  []
  [qf_diffusivity]
    type = MFEMScalarQuadratureFunction
    coefficient = diffusivity
    # match the integration rule order used by the partially assembled DiffusionIntegrator
    order = 3
  []
[]

[Kernels]
  [diff]
    coefficient = qf_diffusivity
  []
[]

[Solvers]
  inactive = 'boomeramg'
  [jacobi]
    type = MFEMOperatorJacobiSmoother
  []
  [main]
    type := MFEMCGSolver
    preconditioner := jacobi
    l_tol := 1e-12
    l_max_its := 2000
  []
[]

[Executioner]
  assembly_level = partial
[]

[Outputs]
  file_base := OutputData/QuadratureFunctionPartialAssembly
[]
