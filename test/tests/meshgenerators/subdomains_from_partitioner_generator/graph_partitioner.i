[Mesh]
  [square]
    type = GeneratedMeshGenerator
    dim = 2
    nx = 4
    ny = 2
  []
  [split]
    type = SubdomainsFromPartitionerGenerator
    input = square
    offset = 1
    num_partitions = 2
  []
  [interface]
    type = SideSetsBetweenSubdomainsGenerator
    input = split
    primary_block = 1
    paired_block = 2
    new_boundary = interface
  []

  [Partitioner]
    type = LibmeshPartitioner
    partitioner = metis
  []
[]

[Postprocessors]
  # Two compact halves of the unit square meet along a line of length 1
  [interface_length]
    type = AreaPostprocessor
    boundary = interface
  []
[]

[Problem]
  solve = false
[]

[Executioner]
  type = Steady
[]

[Outputs]
  csv = true
  execute_on = 'FINAL'
[]
