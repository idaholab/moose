# Transient diffusion du/dt - div(D grad u) = H(t) s(y) on a 1 x 1 x 0.1 slab, with u = 0 on y = 0
# and u = max(t, 0) on y = 1, where s is the steady solution of div(D grad s) = 0 with s(0) = 0 and
# s(1) = 1, and H(t) is 1 for t > 0 and 0 otherwise. The exact solution is u = max(t, 0) s(y), which
# backward Euler reproduces when t = 0 is a step boundary.
#
# The run starts at t = 1 from u = s. The mesh is refined during the first time step, which must
# then be solved again from its start on the refined mesh, rather than a further step being taken.
# The time average of u since t = 0 starts from its value at t = 1, s / 2, and is carried through
# the refinement, where it enters the first step's average with weight 1 - dt / t = 0.8.
#
# Started instead at t = -0.25 from u = 0, the solution and so the error estimate are zero after the
# first step, which is therefore not refined. The refinement is then done in the second step.

[Mesh]
  type = MFEMFileMesh
  file = ../mesh/square.msh
  nonconforming = true
[]

[Adaptivity]
  [Indicators]
    [l2zz]
      type = MFEML2ZienkiewiczZhuIndicator
      variable = u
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
[]

[Variables]
  [u]
    type = MFEMVariable
    fespace = H1FESpace
  []
[]

[AuxVariables]
  [average_u]
    type = MFEMVariable
    fespace = H1FESpace
  []
[]

[ICs]
  [u_ic]
    type = MFEMScalarIC
    variable = u
    coefficient = s
  []
  [average_u_ic]
    type = MFEMScalarIC
    variable = average_u
    coefficient = half_s
  []
[]

[AuxKernels]
  [average]
    type = MFEMScalarTimeAverageAux
    variable = average_u
    source = u
  []
[]

[Functions]
  [D]
    type = ParsedFunction
    expression = 1+1/(1+exp(20*y-10))
  []
  [s]
    type = ParsedFunction
    expression = (20*y+log(exp(20*y)+2*exp(10))-log(1+2*exp(10)))/(30+log(2+exp(10))-log(1+2*exp(10)))
  []
  [half_s]
    type = ParsedFunction
    expression = s/2
    symbol_names = s
    symbol_values = s
  []
  [source]
    type = ParsedFunction
    expression = if(t>0,s,0)
    symbol_names = s
    symbol_values = s
  []
  [solution]
    type = ParsedFunction
    expression = max(t,0)*s
    symbol_names = s
    symbol_values = s
  []
  [top_value]
    type = ParsedFunction
    expression = max(t,0)
  []
[]

[Kernels]
  [dudt]
    type = MFEMTimeDerivativeMassKernel
    variable = u
  []
  [diff]
    type = MFEMDiffusionKernel
    variable = u
    coefficient = D
  []
  [source]
    type = MFEMDomainLFKernel
    variable = u
    coefficient = source
  []
[]

[BCs]
  [top]
    type = MFEMScalarDirichletBC
    variable = u
    boundary = 4
    coefficient = top_value
  []
  [bottom]
    type = MFEMScalarDirichletBC
    variable = u
    boundary = 2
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
  type = MFEMTransient
  device = cpu
  dt = 0.25
  start_time = 1.0
  end_time = 2.0
[]

[Postprocessors]
  [error]
    type = MFEML2Error
    variable = u
    function = solution
  []
  [average_u_value]
    type = MFEMElementAverageValue
    variable = u
  []
  [time_average_u_value]
    type = MFEMElementAverageValue
    variable = average_u
  []
[]

[Outputs]
  csv = true
  file_base = OutputData/TransientDiffusionAMR
[]
