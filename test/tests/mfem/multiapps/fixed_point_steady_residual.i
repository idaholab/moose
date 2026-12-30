# Solves -Div(Grad u) = s with u = 0 on the boundary, where the sub-app sets the source to
# s = 1 + (average of u). The fixed point iterations stop when the residual of the parent, assembled
# with the latest s, has dropped by the relative tolerance.

[Mesh]
  type = MFEMFileMesh
  file = ../mesh/square.e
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

[BCs]
  [dirichlet]
    type = MFEMScalarDirichletBC
    variable = u
    coefficient = 0.0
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
    coefficient = from_sub
  []
[]

[Solvers]
  [boomeramg]
    type = MFEMHypreBoomerAMG
  []
  [main]
    type = MFEMHyprePCG
    preconditioner = boomeramg
    # Far below the fixed point tolerance, so the residual measures the coupling error alone
    l_tol = 1e-14
  []
[]

[Postprocessors]
  [coupling_its]
    type = NumFixedPointIterations
    execute_on = 'initial timestep_end'
  []
  [u_average]
    type = MFEMElementAverageValue
    variable = u
  []
  # MultiAppPostprocessorTransfer transfers from postprocessors that are user objects, which MFEM
  # postprocessors are not
  [to_sub]
    type = ParsedPostprocessor
    expression = 'u_average'
    pp_names = 'u_average'
  []
  # A nonzero default gives a nonzero residual before the first solve, against which the
  # relative fixed point tolerance is measured
  [from_sub]
    type = Receiver
    default = 1
  []
[]

[MultiApps]
  [sub]
    type = FullSolveMultiApp
    input_files = sub_fixed_point_steady.i
    execute_on = timestep_begin
  []
[]

[Transfers]
  [to_sub]
    type = MultiAppPostprocessorTransfer
    to_multi_app = sub
    from_postprocessor = to_sub
    to_postprocessor = from_parent
  []
  [from_sub]
    type = MultiAppPostprocessorTransfer
    from_multi_app = sub
    from_postprocessor = to_parent
    to_postprocessor = from_sub
    reduction_type = SUM
  []
[]

[Executioner]
  type = MFEMSteady
  fixed_point_max_its = 20
  # Tight enough to take several iterations, so convergence is decided by the residual
  fixed_point_rel_tol = 1e-8
[]

[Outputs]
  csv = true
[]
