# u' = -u, which Crank-Nicolson integrates as u_{n+1} = u_n (1 - dt / 2) / (1 + dt / 2). Run as a
# sub-app by cranic_reexecute.i, each run starts from the solution the last one finished with.

[Mesh]
  type = GeneratedMesh
  dim = 1
[]

[Variables]
  [u]
    initial_condition = 1
  []
[]

[Kernels]
  [time]
    type = TimeDerivative
    variable = u
  []
  [decay]
    type = Reaction
    variable = u
  []
[]

[Postprocessors]
  [u]
    type = ElementAverageValue
    variable = u
  []
[]

[Executioner]
  type = Transient
  scheme = crank-nicolson
  solve_type = NEWTON
  num_steps = 5
  dt = 0.1
  nl_abs_tol = 1e-12
[]
