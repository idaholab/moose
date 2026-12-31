# A QUAD9 block with a second-order variable next to a QUAD4 block with a first-order variable.
# SECOND LAGRANGE is not defined on QUAD4, so assembly must skip it on the QUAD4 block.

[Mesh]
  [a]
    type = GeneratedMeshGenerator
    dim = 2
    nx = 4
    ny = 4
    elem_type = QUAD9
    subdomain_ids = 0
    boundary_name_prefix = a
  []
  [b]
    type = GeneratedMeshGenerator
    dim = 2
    nx = 4
    ny = 4
    xmin = 2
    xmax = 3
    elem_type = QUAD4
    subdomain_ids = 1
    boundary_name_prefix = b
    boundary_id_offset = 10
  []
  [combine]
    type = CombinerGenerator
    inputs = 'a b'
  []
[]

[Variables]
  [v]
    order = SECOND
    block = 0
  []
  [T]
    block = 1
  []
[]

[Kernels]
  [dv]
    type = ADDiffusion
    variable = v
  []
  [dT]
    type = Diffusion
    variable = T
  []
[]

[BCs]
  [v0]
    type = DirichletBC
    variable = v
    boundary = a_left
    value = 0
  []
  [v_flux]
    type = NeumannBC
    variable = v
    boundary = a_top
    value = 1
  []
  [T0]
    type = DirichletBC
    variable = T
    boundary = b_left
    value = 0
  []
  [T_flux]
    type = NeumannBC
    variable = T
    boundary = b_top
    value = 1
  []
[]

[Executioner]
  type = Steady
  solve_type = NEWTON
[]

[Outputs]
  exodus = true
[]
