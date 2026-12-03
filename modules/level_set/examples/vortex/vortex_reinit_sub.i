[Mesh]
  type = GeneratedMesh
  dim = 2
  xmax = 1
  ymax = 1
  # nx and ny are set by the parent, vortex_reinit.i
  nx = 64
  ny = 64
  elem_type = QUAD9
  second_order = true
[]

[Variables/phi]
    family = LAGRANGE
[]

[AuxVariables]
  [phi_0]
    family = LAGRANGE
  []
  # The parent's refinement flags, when run with vortex_reinit_adaptive.i
  [marker]
    family = MONOMIAL
    order = CONSTANT
  []
  [normal]
    family = LAGRANGE_VEC
  []
[]

[Kernels]
  [time]
    type = TimeDerivative
    variable = phi
  []
  [reinit]
    type = LevelSetOlssonReinitialization
    variable = phi
    phi_0 = phi_0
    normal = normal
    # Diffuse along the normal only (Olsson, Kreiss and Zahedi, 2007), so the interface is not moved by its curvature.
    use_modified_reinitilization_formulation = true
    # epsilon is set by the parent, vortex_reinit.i
  []
[]

[Problem]
  type = LevelSetReinitializationProblem
[]

[UserObjects]
  # The continuous nodal normal, from a lumped L2 projection of grad phi_0
  [normal]
    type = LevelSetNodalNormal
    level_set = phi_0
    normal = normal
  []
[]

[Preconditioning/smp]
    type = SMP
    full = true
[]

[Executioner]
  type = Transient
  solve_type = NEWTON
  start_time = 0
  # One pseudo-time step per time step, which restores the profile that the advection smears.
  num_steps = 1
  nl_abs_tol = 1e-14
  scheme = crank-nicolson
  line_search = none
  petsc_options_iname = '-pc_type -pc_factor_mat_solver_type'
  petsc_options_value = 'lu       superlu_dist'
  # dt is set by the parent, vortex_reinit.i, to epsilon / 2
[]

[Outputs]
[]
