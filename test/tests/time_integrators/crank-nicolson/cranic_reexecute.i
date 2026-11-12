# Runs the Crank-Nicolson transient in cranic_reexecute_sub.i in full at each of two time steps, so
# the second run initializes the time integrator again on a system that has already solved. After
# n steps in all, u = ((1 - dt / 2) / (1 + dt / 2))^n.

[Mesh]
  type = GeneratedMesh
  dim = 1
[]

[Problem]
  solve = false
[]

[MultiApps]
  [sub]
    type = FullSolveMultiApp
    input_files = cranic_reexecute_sub.i
    execute_on = TIMESTEP_END
  []
[]

[Transfers]
  [u]
    type = MultiAppPostprocessorTransfer
    from_multi_app = sub
    from_postprocessor = u
    to_postprocessor = u
    reduction_type = average
  []
[]

[Postprocessors]
  [u]
    type = Receiver
  []
[]

[Executioner]
  type = Transient
  num_steps = 2
[]

[Outputs]
  csv = true
[]
