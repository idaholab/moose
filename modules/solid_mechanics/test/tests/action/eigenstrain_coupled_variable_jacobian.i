# Jacobian of the stress divergence kernels created by the QuasiStatic SolidMechanics Physics with
# respect to a nonlinear variable eta, on which the eigenstrain depends through CompositeEigenstrain
# (weights eta^2 and 1 - eta^2). The physics couples eta to its kernels without any input.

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
  [eta]
  []
[]

[ICs]
  # nonuniform, so that the eigenstrain and its derivative vary over the mesh
  [eta]
    type = FunctionIC
    variable = eta
    function = '0.2 + 0.3 * x + 0.4 * y'
  []
[]

[Kernels]
  [diffusion]
    type = Diffusion
    variable = eta
  []
[]

[Physics/SolidMechanics/QuasiStatic/all]
  strain = SMALL
  add_variables = true
  automatic_eigenstrain_names = true
[]

[Materials]
  [elasticity_tensor]
    type = ComputeIsotropicElasticityTensor
    youngs_modulus = 1
    poissons_ratio = 0.3
  []
  # two different constant eigenstrains, so that d(eigenstrain)/d(eta) has normal and shear parts
  [s1]
    type = GenericConstantRankTwoTensor
    tensor_name = s1
    tensor_values = '0.1 0.05 0 0.05 -0.02 0 0 0 0'
  []
  [s2]
    type = GenericConstantRankTwoTensor
    tensor_name = s2
    tensor_values = '-0.03 0 0 0 0.08 0 0 0 0'
  []
  [h1]
    type = DerivativeParsedMaterial
    property_name = h1
    coupled_variables = eta
    expression = 'eta^2'
  []
  [h2]
    type = DerivativeParsedMaterial
    property_name = h2
    coupled_variables = eta
    expression = '1 - eta^2'
  []
  [eigenstrain]
    type = CompositeEigenstrain
    tensors = 's1 s2'
    weights = 'h1 h2'
    coupled_variables = eta
    eigenstrain_name = eigenstrain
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
