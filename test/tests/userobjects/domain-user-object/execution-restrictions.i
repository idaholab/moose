# Four elements split into two blocks (block 0 on y < 1, block 1 on y > 1):
#
#               top (2 sides)
#          +--------+--------+
#          | block1 | block1 |
# left     +========+========+   right   (sideset 'mid': 2 sides on primary_block = 0)
#          | block0 | block0 |
#          +--------+--------+
#              bottom (2 sides)
#
# Total counts across the mesh:
# - 4 elements (2 in block 0, 2 in block 1)
# - 8 external sides (2 bottom, 2 top, 2 left, 2 right; 4 on block 0, 4 on block 1)
# - 10 boundary sides including 'mid' (8 external + 2 on 'mid'; 6 on block 0)
# - 4 internal sides (1 inside block 0, 1 inside block 1, 2 between block 0 and block 1)

[Mesh]
  [gen]
    type = GeneratedMeshGenerator
    dim = 2
    nx = 2
    ny = 2
    xmin = 0
    xmax = 2
    ymin = 0
    ymax = 2
  []
  [upper_block]
    type = SubdomainBoundingBoxGenerator
    input = gen
    bottom_left = '0 1 0'
    top_right = '2 2 0'
    block_id = 1
  []
  [interface]
    type = SideSetsBetweenSubdomainsGenerator
    input = upper_block
    primary_block = 0
    paired_block = 1
    new_boundary = mid
  []
[]

[Problem]
  solve = false
[]

[Materials]
  active = ''
  [test_mat]
    type = BoundaryMaterialReinitTest
    property = test_prop
  []
[]

[UserObjects]
  [domain_uo]
    type = TestDomainUserObject
    execute_on = TIMESTEP_END
  []
[]

[Executioner]
  type = Steady
[]
