# Jacobian of the stress divergence kernels with respect to a nonlinear temperature when an
# eigenstrain of one name is declared on two blocks, but its temperature derivative only on one.
# Block 0 has a thermal expansion eigenstrain, block 1 a constant eigenstrain of the same name.
# The material constants are arbitrary test values.

[GlobalParams]
  displacements = 'disp_x disp_y'
[]

[Mesh]
  [gen]
    type = GeneratedMeshGenerator
    dim = 2
    nx = 2
    ny = 1
  []
  [block_1]
    type = SubdomainBoundingBoxGenerator
    input = gen
    bottom_left = '0.5 0 0'
    top_right = '1 1 0'
    block_id = 1
  []
[]

[Variables]
  [T]
  []
[]

[ICs]
  # nonuniform, so that the thermal eigenstrain varies over the mesh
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
  strain = SMALL
  add_variables = true
  temperature = T
  eigenstrain_names = eigenstrain
[]

[Materials]
  [elasticity_tensor]
    type = ComputeIsotropicElasticityTensor
    youngs_modulus = 1
    poissons_ratio = 0.3
  []
  [thermal_expansion]
    type = ComputeThermalExpansionEigenstrain
    block = 0
    temperature = T
    thermal_expansion_coeff = 0.1
    stress_free_temperature = 0
    eigenstrain_name = eigenstrain
  []
  [constant_eigenstrain]
    type = GenericConstantRankTwoTensor
    block = 1
    tensor_name = eigenstrain
    tensor_values = '0.01 0 0 0 0.02 0 0 0 0'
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
