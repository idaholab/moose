# Laplace's equation with u = t + x prescribed on every boundary and no forcing. This u satisfies
# Laplace's equation and is linear in x, so it is the exact solution. A first-order basis spans it,
# so for a C0 family of any order the average should be t + 0.5 and the L2 error should be zero to
# round-off.
#
# We must make sure that libMesh projects the prescribed values again before each solve, at the time
# of that solve. A wrong time would show up directly in both postprocessors.

[Mesh]
  [square]
    type = GeneratedMeshGenerator
    dim = 2
    nx = 4
    ny = 4
    elem_type = QUAD9
  []
[]

[Variables]
  [u]
    family = HIERARCHIC
    order = SECOND
  []
[]

[Functions]
  [ramp]
    type = ParsedFunction
    expression = 't + x'
  []
[]

[Kernels]
  [diff]
    type = Diffusion
    variable = u
  []
[]

[BCs]
  [all]
    type = FunctionLibmeshDirichletBC
    variable = u
    boundary = 'left right top bottom'
    function = ramp
  []
[]

[Executioner]
  type = Transient
  num_steps = 3
  dt = 0.5
  solve_type = NEWTON
  nl_rel_tol = 1e-12
[]

[Postprocessors]
  [avg_u]
    type = ElementAverageValue
    variable = u
  []
  [l2_err]
    type = ElementL2Error
    variable = u
    function = ramp
  []
[]

[Outputs]
  csv = true
[]
