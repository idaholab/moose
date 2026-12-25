!include stateful.i

# Solve p^2 = 4 on the neighbor. The jump is the primary resistance minus 2.
[Materials]
  [equation_neighbor]
    type = RecomputeMaterial
    boundary = interface
    boundary_side = neighbor
    compute = false
    f_name = f
    f_prime_name = df
    p_name = p
    constant = 4
  []
  [root]
    type = NewtonMaterial
    boundary = interface
    boundary_side = neighbor
    material = equation_neighbor
    f_name = f
    f_prime_name = df
    p_name = p
  []
[]

[UserObjects/jump]
  property_neighbor = p
[]
