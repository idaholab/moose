# Laplace's equation with u = x * y prescribed on every boundary and no forcing. That function is
# harmonic and lies in the second-order hierarchic space. So it is the exact solution, and the L2
# error against it is zero to round-off.
#
# Every element of the thin strip touches the boundary. So libMesh's threaded constraint loop
# evaluates the prescribed value on all of its threads at the same time. A thread that evaluates a
# function shared with another thread can read the other thread's point, which shows as an L2 error
# far above round-off.

[Mesh]
  [strip]
    type = GeneratedMeshGenerator
    dim = 2
    nx = 4000
    ny = 1
    ymax = 0.01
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
  [g]
    type = ParsedFunction
    expression = 'x * y'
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
    function = g
  []
[]

[Executioner]
  type = Steady
  solve_type = NEWTON
  petsc_options_iname = '-pc_type'
  petsc_options_value = 'lu'
  nl_abs_tol = 1e-14
[]

[Postprocessors]
  [l2_err]
    type = ElementL2Error
    variable = u
    function = g
  []
[]

[Outputs]
  csv = true
[]
