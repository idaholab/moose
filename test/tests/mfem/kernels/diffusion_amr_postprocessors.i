# Steady diffusion on a 1 x 1 x 0.1 slab, with c = 0 on y = 0 and c = 1 on y = 1 and adaptive
# refinement driven by the L2 Zienkiewicz-Zhu indicator. Postprocessors that hold a linear form on
# a variable's FE space, or on an FE space of their own, are evaluated after refinement has
# changed the size of those spaces, and samplers after it has changed the elements containing
# their points. The exact solution depends on y only, giving the reference values
#   average      = int_0^1 c dy               = 0.41791
#   grad_norm_sq = 0.1 * int_0^1 (dc/dy)^2 dy = 0.10926
#   top_flux     = 0.1 * dc/dy(y = 1)         = 0.13648
#   c(y = 0.45), c(y = 0.55)                  = 0.31286, 0.40462
#   D(y = 0.45), D(y = 0.55)                  = 1.73106, 1.26894

[Mesh]
  type = MFEMFileMesh
  file = ../mesh/square.msh
  nonconforming = true
[]

[Adaptivity]
  [Indicators]
    [l2zz]
      type = MFEML2ZienkiewiczZhuIndicator
      variable = concentration
      kernel = diff
    []
  []
  [Markers]
    [ref]
      type = MFEMRefinementMarker
      # Refine only the elements whose estimated error exceeds 70% of the largest, so that each
      # pass refines part of the mesh and leaves it nonconforming
      threshold = 0.7
      indicator = l2zz
      max_h_level = 2
    []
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
  [HCurlFESpace]
    type = MFEMVectorFESpace
    fec_type = ND
    fec_order = FIRST
  []
[]

[Variables]
  [concentration]
    type = MFEMVariable
    fespace = H1FESpace
  []
[]

[AuxVariables]
  [concentration_gradient]
    type = MFEMVariable
    fespace = HCurlFESpace
  []
[]

[AuxKernels]
  [grad]
    type = MFEMGradAux
    variable = concentration_gradient
    source = concentration
  []
[]

[BCs]
  [top]
    type = MFEMScalarDirichletBC
    variable = concentration
    boundary = 4
    coefficient = 1
  []
  [bottom]
    type = MFEMScalarDirichletBC
    variable = concentration
    boundary = 2
  []
[]

[Functions]
  [D]
    type = ParsedFunction
    expression = 1+1/(1+exp(20*y-10))
  []
  [solution]
    type = ParsedFunction
    expression = (20*y+log(exp(20*y)+2*exp(10))-log(1+2*exp(10)))/(30+log(2+exp(10))-log(1+2*exp(10)))
  []
[]

[Kernels]
  [diff]
    type = MFEMDiffusionKernel
    variable = concentration
    coefficient = D
  []
[]

[Solvers]
  [boomeramg]
    type = MFEMHypreBoomerAMG
  []
  [main]
    type = MFEMHypreGMRES
    preconditioner = boomeramg
    # Converge the linear solves to round-off, so that the results do not depend on the number of
    # iterations taken
    l_tol = 1e-16
  []
[]

[Executioner]
  type = MFEMSteady
  device = cpu
[]

[Postprocessors]
  [error]
    type = MFEML2Error
    variable = concentration
    function = solution
  []
  [average]
    type = MFEMElementAverageValue
    variable = concentration
  []
  [grad_norm_sq]
    type = MFEMVectorFEInnerProductIntegralPostprocessor
    primal_variable = concentration_gradient
    dual_variable = concentration_gradient
  []
  [top_flux]
    type = MFEMVectorBoundaryFluxIntegralPostprocessor
    variable = concentration_gradient
    boundary = 4
  []
[]

[VectorPostprocessors]
  [concentration_sample]
    type = MFEMVariablePointValueSampler
    variables = concentration
    points = '0.3 0.45 0.05  0.7 0.55 0.05'
  []
  [D_sample]
    type = MFEMScalarCoefficientPointValueSampler
    coefficient = D
    points = '0.3 0.45 0.05  0.7 0.55 0.05'
  []
[]

[Outputs]
  csv = true
  file_base = OutputData/DiffusionAMRPostprocessors
[]
