# Laplace's equation with a constant value on every boundary and no forcing. The exact solution is
# that constant. A first-order basis spans it, so for a C0 family of any order both postprocessors
# should equal the boundary value to round-off.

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

[Kernels]
  [diff]
    type = Diffusion
    variable = u
  []
[]

[BCs]
  [all]
    type = LibmeshDirichletBC
    variable = u
    boundary = 'left right top bottom'
    value = 1
  []
[]

[Executioner]
  type = Steady
  solve_type = NEWTON
  nl_rel_tol = 1e-12
[]

[Postprocessors]
  [avg_u]
    type = ElementAverageValue
    variable = u
  []
  [max_u]
    type = ElementExtremeValue
    variable = u
  []
[]

[Outputs]
  csv = true
[]
