[Mesh]
  [layer1]
    type = GeneratedMeshGenerator
    dim = 2
    nx = 2
    ny = 2
    subdomain_ids = '1 1 1 1'
  []
  [name1]
    type = RenameBlockGenerator
    input = layer1
    old_block = 1
    new_block = bottom_layer
  []

  [layer2]
    type = GeneratedMeshGenerator
    dim = 2
    nx = 2
    ny = 2
    subdomain_ids = '2 2 2 2'
  []
  [name2]
    type = RenameBlockGenerator
    input = layer2
    old_block = 2
    new_block = middle_layer
  []

  [layer3]
    type = GeneratedMeshGenerator
    dim = 2
    nx = 2
    ny = 2
    subdomain_ids = '3 3 3 3'
  []
  [name3]
    type = RenameBlockGenerator
    input = layer3
    old_block = 3
    new_block = top_layer
  []

  [stack_them]
    type = StackGenerator
    inputs = 'name1 name2 name3'
    dim = 2
    interface_boundaries = 'lower_interface upper_interface'
    new_top_boundary = stack_top
    new_bottom_boundary = stack_bottom
  []
[]

[Outputs]
  exodus = true
[]
