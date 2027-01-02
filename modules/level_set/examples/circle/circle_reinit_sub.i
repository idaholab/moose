[Mesh]
  type = GeneratedMesh
  dim = 2
  xmin = 0
  xmax = 1
  ymin = 0
  ymax = 1
  # nx and ny are set by the parent, circle_reinit.i
  nx = 64
  ny = 64
[]

[Variables]
  [phi]
  []
[]

[AuxVariables]
  [phi_0]
  []
  [normal]
    family = LAGRANGE_VEC
  []
[]

[BCs]
  [Periodic]
    [all]
      variable = phi
      auto_direction = 'x y'
    []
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
    # epsilon is set by the parent, circle_reinit.i
  []
[]

[Problem]
  type = LevelSetReinitializationProblem
[]

[UserObjects]
  [normal]
    type = LevelSetNodalNormal
    level_set = phi_0
    normal = normal
  []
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
  petsc_options_iname = '-pc_type -sub_pc_type'
  petsc_options_value = 'asm      ilu'
  # dt is set by the parent, circle_reinit.i, to epsilon / 2
[]

[Outputs]
[]
