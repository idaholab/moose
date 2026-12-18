# u' = -u, which Crank-Nicolson integrates as u_{n+1} = u_n (1 - dt / 2) / (1 + dt / 2). After each time
# step, the sub-app in cranic_transfer_sub.i halves u and copies it back, so the next step starts from the
# halved solution; its old residual must be that of the halved solution too. The postprocessor reports u
# before the halving: after n steps, u = ((1 - dt / 2) / (1 + dt / 2))^n / 2^(n - 1).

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

[MultiApps]
  [halve]
    type = TransientMultiApp
    input_files = cranic_transfer_sub.i
    execute_on = TIMESTEP_END
  []
[]

[Transfers]
  [to_sub]
    type = MultiAppCopyTransfer
    to_multi_app = halve
    source_variable = u
    variable = u
  []
  [from_sub]
    type = MultiAppCopyTransfer
    from_multi_app = halve
    source_variable = half
    variable = u
  []
[]

[Postprocessors]
  [u]
    type = ElementAverageValue
    variable = u
    execute_on = 'INITIAL TIMESTEP_END'
  []
[]

[Executioner]
  type = Transient
  scheme = crank-nicolson
  solve_type = NEWTON
  num_steps = 3
  dt = 0.1
  nl_abs_tol = 1e-12
[]

[Outputs]
  csv = true
[]
