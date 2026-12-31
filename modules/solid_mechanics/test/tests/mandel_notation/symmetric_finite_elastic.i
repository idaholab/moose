[Mesh]
  type = GeneratedMesh
  dim = 3
  nx = 3
  ny = 3
  nz = 3
[]

[GlobalParams]
  displacements = 'disp_x disp_y disp_z'
[]

[Variables]
  # scale with one over Young's modulus
  [disp_x]
    scaling = 1e-10
  []
  [disp_y]
    scaling = 1e-10
  []
  [disp_z]
    scaling = 1e-10
  []
[]

[Kernels]
  [stress_x]
    type = ADSymmetricStressDivergenceTensors
    component = 0
    variable = disp_x
    use_displaced_mesh = true
  []
  [stress_y]
    type = ADSymmetricStressDivergenceTensors
    component = 1
    variable = disp_y
    use_displaced_mesh = true
  []
  [stress_z]
    type = ADSymmetricStressDivergenceTensors
    component = 2
    variable = disp_z
    use_displaced_mesh = true
  []
[]

[BCs]
  [symmy]
    type = DirichletBC
    variable = disp_y
    boundary = bottom
    value = 0
  []
  [symmx]
    type = DirichletBC
    variable = disp_x
    boundary = left
    value = 0
  []
  [symmz]
    type = DirichletBC
    variable = disp_z
    boundary = back
    value = 0
  []
  [tdisp]
    type = DirichletBC
    variable = disp_z
    boundary = front
    value = 0.1
    # Presetting this displacement puts the boundary nodes a full 0.1 ahead of the interior at
    # the first residual evaluation. On the displaced mesh that shears the boundary layer badly
    # enough that the Rashid rotation approximation in the finite strain material fails once the
    # elements are thinner than the imposed displacement.
    preset = false
  []
[]

[Materials]
  [elasticity]
    type = ADSymmetricIsotropicElasticityTensor
    poissons_ratio = 0.3
    youngs_modulus = 1e10
  []
[]

[Materials]
  [strain]
    type = ADSymmetricFiniteStrain
  []
  [stress]
    type = ADSymmetricFiniteStrainElasticStress
  []
[]

[Preconditioning]
  [smp]
    type = SMP
    full = true
  []
[]

[Executioner]
  type = Transient
  dt = 0.05
  solve_type = 'NEWTON'

  petsc_options_iname = '-pc_type -pc_hypre_type'
  petsc_options_value = 'hypre boomeramg'

  dtmin = 0.05
  num_steps = 1
[]

[Outputs]
  exodus = true
[]
