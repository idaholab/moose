[Mesh]
  [gmg]
    type = GeneratedMeshGenerator
    dim = 2
    nx = 16
    ny = 16
  []
  # Partitioned while the block named 'heavy' does not exist yet
  [heavy]
    type = SubdomainBoundingBoxGenerator
    input = gmg
    bottom_left = '0.75 0.75 0'
    top_right = '1 1 0'
    block_id = 1
    show_info = true
  []
  # Only renames, so the partition of the previous mesh would be kept
  [rename]
    type = RenameBlockGenerator
    input = heavy
    old_block = '0 1'
    new_block = 'light heavy'
  []

  [Partitioner]
    type = BlockWeightedPartitioner
    block = 'light heavy'
    weight = '1 16'
  []
[]

[Problem]
  solve = false
[]

[Executioner]
  type = Steady
[]

[VectorPostprocessors]
  # Sum of the element weights on each process
  [work]
    type = WorkBalance
    balances = 'num_elems'
    execute_on = initial
    outputs = none
  []
[]

[Postprocessors]
  # Balanced when close to the total weight 496 divided by the number of processes
  [max_weight]
    type = StatVector
    stat = max
    object = work
    vector = num_elems
    execute_on = initial
  []
[]

[Outputs]
  csv = true
  execute_on = initial
[]
