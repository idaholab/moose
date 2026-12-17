# -div grad u + u = lambda u on the unit square with periodic boundaries. The smallest eigenvalue is
# 1, and its eigenvector is a constant, which the discrete space contains. The periodic boundaries
# constrain degrees of freedom, so the eigen solve uses the condensed matrices.

[Mesh]
  [square]
    type = GeneratedMeshGenerator
    dim = 2
    nx = 4
    ny = 4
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
  [reaction]
    type = Reaction
    variable = u
  []
  [rhs]
    type = CoefReaction
    variable = u
    coefficient = -1
    extra_vector_tags = 'eigen'
  []
[]

[BCs]
  [Periodic]
    [all]
      auto_direction = 'x y'
      variable = u
    []
  []
[]

[Executioner]
  type = Eigenvalue
  solve_type = KRYLOVSCHUR
  which_eigen_pairs = SMALLEST_MAGNITUDE
[]

[VectorPostprocessors]
  [eigenvalues]
    type = Eigenvalues
    execute_on = 'timestep_end'
  []
[]

[Outputs]
  csv = true
  execute_on = 'timestep_end'
[]
