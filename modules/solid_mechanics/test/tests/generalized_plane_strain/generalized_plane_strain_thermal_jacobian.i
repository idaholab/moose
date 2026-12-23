# Jacobian of the displacement and out-of-plane equations with respect to a nonlinear temperature,
# with the eigenstrain names collected automatically by the physics block

[GlobalParams]
  displacements = 'disp_x disp_y'
[]

[Mesh]
  [gen]
    type = GeneratedMeshGenerator
    dim = 2
    nx = 2
    ny = 2
  []
[]

[Variables]
  [T]
  []
  [scalar_strain_zz]
    order = FIRST
    family = SCALAR
  []
[]

[ICs]
  [T]
    type = FunctionIC
    variable = T
    function = '1 + x + 2 * y'
  []
[]

[Kernels]
  [diffusion]
    type = Diffusion
    variable = T
  []
[]

[Physics/SolidMechanics/QuasiStatic/all]
  planar_formulation = GENERALIZED_PLANE_STRAIN
  scalar_out_of_plane_strain = scalar_strain_zz
  add_variables = true
  strain = SMALL
  temperature = T
  automatic_eigenstrain_names = true
[]

[Materials]
  [elasticity_tensor]
    type = ComputeIsotropicElasticityTensor
    youngs_modulus = 1
    poissons_ratio = 0.3
  []
  [thermal_expansion]
    type = ComputeThermalExpansionEigenstrain
    temperature = T
    thermal_expansion_coeff = 1
    stress_free_temperature = 0
    eigenstrain_name = thermal_expansion
  []
  [stress]
    type = ComputeLinearElasticStress
  []
[]

[BCs]
  [left_x]
    type = DirichletBC
    variable = disp_x
    boundary = left
    value = 0
  []
  [bottom_y]
    type = DirichletBC
    variable = disp_y
    boundary = bottom
    value = 0
  []
[]

[Preconditioning]
  [smp]
    type = SMP
    full = true
  []
[]

[Executioner]
  type = Steady
  solve_type = NEWTON
[]
