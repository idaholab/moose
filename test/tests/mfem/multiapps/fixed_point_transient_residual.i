# Solves du/dt - Div(Grad u) = s with u = 0 on the boundary, where the sub-app sets the source to
# s = 1 + (average of u). In every time step, the fixed point iterations stop when the residual of
# the parent, assembled for the step with the latest s, has dropped by the relative tolerance.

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
  [time_derivative]
    type = MFEMTimeDerivativeMassKernel
    variable = u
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
  # The source before the first transfer from the sub-app, which the initial residual of the first
  # time step is assembled with
  [from_sub]
    type = Receiver
    default = 1
  []
[]

[MultiApps]
  # A transient parent iterating on the coupling does not advance its sub-apps automatically,
  # which FullSolveMultiApp does not support, so the sub-app takes time steps instead
  [sub]
    type = TransientMultiApp
    input_files = sub_fixed_point_steady.i
    cli_args = 'Executioner/type=MFEMTransient'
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
  type = MFEMTransient
  dt = 0.1
  num_steps = 3
  fixed_point_max_its = 20
  # Each iteration reduces the residual by a factor of about 0.024, so the relative residual is about
  # 3e-7 after five iterations and 7e-9 after six in every time step. This tolerance lies between
  # them, with a wide margin on either side, so convergence is decided by the residual after six
  # iterations.
  fixed_point_rel_tol = 5e-8
[]

[Outputs]
  csv = true
[]
