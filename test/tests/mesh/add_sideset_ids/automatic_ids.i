[Problem]
  solve = false
[]

[Mesh]
  [line]
    type = CartesianMeshGenerator
    dim = 1
    # Separate the largest block ID (left end) from the largest boundary ID (right end).
    # Leave enough elements between them for the ghost layers of two partitions.
    dx = '1 3'
    ix = '4 12'
    subdomain_id = '2 1'
  []
  [name_block]
    type = RenameBlockGenerator
    input = line
    old_block = 2
    new_block = existing
  []

  add_subdomain_names = 'existing new_block'
  add_sideset_names = 'right new_side'
  add_nodeset_names = 'left new_node'
[]

[UserObjects]
  [check]
    type = CheckMeshIDsByName
    subdomain_names = 'existing new_block'
    subdomain_ids = '2 3'
    boundary_names = 'left right new_side new_node'
    boundary_ids = '0 1 2 3'
    execute_on = TIMESTEP_END
  []
[]

[Executioner]
  type = Transient
  num_steps = 2
  dt = 1
[]
