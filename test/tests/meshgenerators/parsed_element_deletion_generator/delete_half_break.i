[Mesh]
  [msh]
    type = CartesianMeshGenerator
    dim = 2
    dx = '1 1 1 1'
    dy = '1 1'
    ix = '1 1 1 1'
    iy = '1 1'
    subdomain_id = '0 1 2 3
                    0 1 2 3'
  []
  [split]
    input = msh
    type = BreakMeshByBlockGenerator
    block_pairs = '0 1;
                   2 3'
  []
  # Removes only the upper element of block 0, so that the element of block 0 below it keeps its
  # neighbor across the split interface with block 1, while the element of block 1 beside the
  # deleted one has lost its partner
  [cut]
    type = ParsedElementDeletionGenerator
    input = split
    expression = 'x < 1 & y > 1'
  []
[]

[Outputs]
  exodus = true
[]
