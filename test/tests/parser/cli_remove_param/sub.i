[Mesh]
  [square]
    type = GeneratedMeshGenerator
    nx = 2                     # Removed via --remove-param in the MultiApp cli_args
    ny = 2
    dim = 2
  []
[]

[Variables]
  [u]
  []
[]

[Kernels]
  [diff]
    type = Diffusion
    variable = u
  []
[]

[BCs]
  [left]
    type = DirichletBC
    variable = u
    boundary = left
    value = 0
  []
  [right]
    type = DirichletBC
    variable = u
    boundary = right
    value = 1
  []
[]

[Executioner]
  type = Steady
  solve_type = 'PJFNK'
[]

[Postprocessors]
  [num_elems]
    type = NumElements
    execute_on = 'initial timestep_end'
  []
[]

[Outputs]
  csv = true
[]
