# Pure Neumann diffusion of u has the constant field as its nullspace and transpose nullspace.
# The field split gives these modes to the split of u. The Dirichlet problems for v and w are
# nonsingular. Their constant fields are a near nullspace, which the split of v and w gets
# together with the block size of the two variables.

[Mesh]
  type = GeneratedMesh
  dim = 2
  nx = 6
  ny = 6
  # A nonuniform mesh makes the nodal and the integral means of u differ
  bias_x = 1.3
[]

[NullSpaces]
  [constant_u]
    type = FunctionNullSpace
    variables = u
    functions = 1
    spaces = 'nullspace transpose_nullspace'
  []
  [constant_v]
    type = FunctionNullSpace
    variables = v
    functions = 1
    spaces = near_nullspace
  []
  [constant_w]
    type = FunctionNullSpace
    variables = w
    functions = 1
    spaces = near_nullspace
  []
[]

[Variables]
  [u]
  []
  [v]
  []
  [w]
  []
[]

[Kernels]
  [diff_u]
    type = Diffusion
    variable = u
  []
  # The source has a nonzero mean, so the right hand side is not in the range of the Jacobian
  [source_u]
    type = BodyForce
    variable = u
    function = x
  []
  [diff_v]
    type = Diffusion
    variable = v
  []
  [diff_w]
    type = Diffusion
    variable = w
  []
[]

[BCs]
  [left_v]
    type = DirichletBC
    variable = v
    boundary = left
    value = 0
  []
  [right_v]
    type = DirichletBC
    variable = v
    boundary = right
    value = 1
  []
  [bottom_w]
    type = DirichletBC
    variable = w
    boundary = bottom
    value = 0
  []
  [top_w]
    type = DirichletBC
    variable = w
    boundary = top
    value = 1
  []
[]

[Preconditioning]
  [FSP]
    type = FSP
    topsplit = all
    [all]
      splitting = 'u vw'
    []
    [u]
      vars = u
      petsc_options_iname = '-pc_type'
      petsc_options_value = 'jacobi'
    []
    [vw]
      vars = 'v w'
      petsc_options_iname = '-pc_type'
      petsc_options_value = 'gamg'
    []
    # Splits for the nested split tests
    [uv]
      vars = 'u v'
      splitting = 'u v'
    []
    [v]
      vars = v
      petsc_options_iname = '-pc_type'
      petsc_options_value = 'jacobi'
    []
    [w]
      vars = w
      petsc_options_iname = '-pc_type'
      petsc_options_value = 'jacobi'
    []
    [u_interior]
      vars = u
      unsides = 'left right bottom top'
      petsc_options_iname = '-pc_type'
      petsc_options_value = 'jacobi'
    []
    [u_boundary]
      vars = u
      sides = 'left right bottom top'
      petsc_options_iname = '-pc_type'
      petsc_options_value = 'jacobi'
    []
  []
[]

[Postprocessors]
  [u_left]
    type = PointValue
    variable = u
    point = '0 0.5 0'
  []
  [u_right]
    type = PointValue
    variable = u
    point = '1 0.5 0'
  []
  [u_dof_sum]
    type = NodalSum
    variable = u
  []
  [v_middle]
    type = PointValue
    variable = v
    point = '0.5 0.5 0'
  []
  [w_middle]
    type = PointValue
    variable = w
    point = '0.5 0.5 0'
  []
[]

[Executioner]
  type = Steady
  solve_type = NEWTON
  # PETSc removes the nullspace from the Krylov iterates only with left preconditioning
  petsc_options = '-ksp_view'
  petsc_options_iname = '-snes_type -ksp_type -ksp_pc_side -ksp_norm_type -ksp_gmres_restart'
  petsc_options_value = 'ksponly gmres left preconditioned 200'
  l_tol = 1e-12
  l_max_its = 200
[]

[Outputs]
  csv = true
[]
