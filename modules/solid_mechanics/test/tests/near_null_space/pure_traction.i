# Plane strain elasticity of a plate with balanced tractions on its top and bottom edges and no
# Dirichlet conditions. The rigid body modes span the nullspace of the stiffness matrix. PETSc
# checks that the stiffness matrix maps each mode to zero.

[GlobalParams]
  displacements = 'disp_x disp_y'
[]

[Mesh]
  type = GeneratedMesh
  dim = 2
  nx = 4
  ny = 4
  xmin = 1
  xmax = 2
[]

[NullSpaces]
  [rigid_body]
    type = RigidBodyNullSpace
    displacements = 'disp_x disp_y'
    spaces = 'nullspace transpose_nullspace'
  []
[]

[Physics/SolidMechanics/QuasiStatic/all]
  strain = SMALL
  add_variables = true
[]

[BCs]
  [pull_top]
    type = NeumannBC
    variable = disp_y
    boundary = top
    value = 1
  []
  [pull_bottom]
    type = NeumannBC
    variable = disp_y
    boundary = bottom
    value = -1
  []
[]

# The check of PETSc has an absolute tolerance, so the stiffness is of order one
[Materials]
  [elasticity]
    type = ComputeIsotropicElasticityTensor
    youngs_modulus = 1
    poissons_ratio = 0.3
  []
  [stress]
    type = ComputeLinearElasticStress
  []
[]

[Executioner]
  type = Steady
  solve_type = NEWTON
  petsc_options = '-ksp_test_null_space'
  petsc_options_iname = '-snes_type -ksp_type -pc_type -nl0_mat_null_space_test_view'
  petsc_options_value = 'ksponly gmres jacobi true'
[]
