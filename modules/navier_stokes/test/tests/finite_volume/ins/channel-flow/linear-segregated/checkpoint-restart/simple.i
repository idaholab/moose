[Functions]
  [wall-temperature]
    type = ConstantFunction
    value = 350
  []
[]

[Executioner]
  type = SIMPLE
  rhie_chow_user_object = 'rc'
  momentum_systems = 'u_system v_system'
  pressure_system = 'pressure_system'
  energy_system = 'energy_system'
  # Low relaxation keeps the solve far from convergence after num_iterations, so the result depends
  # on the face mass flux carried between iterations.
  momentum_equation_relaxation = 0.5
  pressure_variable_relaxation = 0.1
  energy_equation_relaxation = 0.5
  num_iterations = 100
  continue_on_max_its = true
  # Unreachable tolerances make every run perform exactly num_iterations iterations.
  pressure_absolute_tolerance = 1e-14
  momentum_absolute_tolerance = 1e-14
  energy_absolute_tolerance = 1e-14
  # Direct solves keep the continuous and restarted runs free of iterative-solver roundoff.
  momentum_petsc_options_iname = '-pc_type'
  momentum_petsc_options_value = 'lu'
  pressure_petsc_options_iname = '-pc_type'
  pressure_petsc_options_value = 'lu'
  energy_petsc_options_iname = '-pc_type'
  energy_petsc_options_value = 'lu'
  print_fields = false
[]
