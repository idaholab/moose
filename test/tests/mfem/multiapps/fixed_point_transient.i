# Solves du/dt - Div(Grad u) = 1 with u = 0 on the boundary, repeating every time step in three fixed
# point iterations. Each iteration solves from the start of the step, so the results are those of a
# single solve per step.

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
    coefficient = 1.0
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
    # Converge the linear solves tightly, so the gold values do not depend on the solver's iterations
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
[]

[Executioner]
  type = MFEMTransient
  dt = 0.01
  num_steps = 3
  fixed_point_min_its = 3
  fixed_point_max_its = 3
  accept_on_max_fixed_point_iteration = true
  # Evaluate the residual norms without a MultiApp, to exercise them in a transient problem
  fixed_point_force_norms = true
[]

[Outputs]
  csv = true
[]
