# The solution u = t is linear in time and constant in space, which Crank-Nicolson integrates
# exactly. The mesh is refined everywhere at the end of the first two time steps, so the old
# residual must be recomputed on the new mesh for the following steps to stay exact.

[Mesh]
  type = GeneratedMesh
  dim = 2
  nx = 2
  ny = 2
[]

[Variables]
  [u]
  []
[]

[Kernels]
  [time]
    type = TimeDerivative
    variable = u
  []
  [source]
    type = BodyForce
    variable = u
    value = 1
  []
[]

[Postprocessors]
  [u]
    type = ElementAverageValue
    variable = u
  []
[]

[Adaptivity]
  marker = uniform
  max_h_level = 2
  [Markers/uniform]
    type = UniformMarker
    mark = refine
  []
[]

[Executioner]
  type = Transient
  scheme = crank-nicolson
  solve_type = NEWTON
  num_steps = 4
  dt = 0.1
  nl_abs_tol = 1e-12
[]

[Outputs]
  csv = true
[]
