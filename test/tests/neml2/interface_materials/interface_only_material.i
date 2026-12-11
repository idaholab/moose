[Mesh]
  [gmg]
    type = GeneratedMeshGenerator
    dim = 2
    nx = 10
    ny = 3
  []
  [A]
    type = SubdomainBoundingBoxGenerator
    input = 'gmg'
    block_id = 0
    block_name = 'A'
    bottom_left = '0 0 0'
    top_right = '0.5 1 0'
  []
  [B]
    type = SubdomainBoundingBoxGenerator
    input = 'A'
    block_id = 1
    block_name = 'B'
    bottom_left = '0.5 0 0'
    top_right = '1 1 0'
  []
  [break]
    type = BreakMeshByBlockGenerator
    input = 'B'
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
  [react]
    type = Reaction
    variable = u
  []
[]

[Materials]
  # Block material used as the NEML2 input.
  [u]
    type = GenericConstantMaterial
    prop_names = 'u'
    prop_values = 0.5
    block = 'A B'
  []
[]

[InterfaceKernels]
  [source]
    type = SimpleCohesiveFlux
    variable = u
    neighbor_var = u
    boundary = 'A_B'
    flux = 's'
    dflux_djump = 'ds/du'
  []
[]

[NEML2]
  input = '../models/custom_model.i'
  device = 'cpu'
  eager = true
  load = '../models/float64.py ../models/test_models.py'

  input_types = 'MATERIAL'
  inputs = 'u'

  derivatives = 's u'

  [source]
    model = 'interface_source'
    block = 'A B'
    volume = false
    interface = 'A_B'
  []
[]

[Executioner]
  type = Steady
  # Use matrix-free Jacobian action because the flux comes from a block material.
  solve_type = PJFNK
  petsc_options_iname = '-pc_type'
  petsc_options_value = 'lu'
  nl_abs_tol = 1e-10
  nl_rel_tol = 1e-08
[]

[Outputs]
  exodus = true
[]
