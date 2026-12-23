# Jacobian of power law creep with an activation energy combined with plasticity with a
# temperature-dependent yield stress and a temperature-dependent elasticity tensor, with temperature
# as a nonlinear variable. The prescribed top displacement makes both models active at the first
# Jacobian evaluation. The initial displacements differ from the boundary values so that every
# element deforms at that evaluation. Lengths of 1000 keep the finite difference perturbation of the
# displacements small compared to the yield strain.

[GlobalParams]
  displacements = 'disp_x disp_y'
[]

[Mesh]
  [gen]
    type = GeneratedMeshGenerator
    dim = 2
    ny = 2
    xmin = 1000
    xmax = 2000
    ymax = 1000
  []
[]

[Variables]
  [T]
  []
[]

[Functions]
  # Flow stress curves of temperature_dependent_hardening, equal at the yield point to the yield
  # stress function of plasticity, with a hardening slope that decreases with temperature
  [hardening_600]
    type = PiecewiseLinear
    x = '0 10'
    y = '1 101'
  []
  [hardening_800]
    type = PiecewiseLinear
    x = '0 10'
    y = '0.8 50.8'
  []
[]

[ICs]
  [T]
    type = FunctionIC
    variable = T
    function = '600 + 0.05 * x + 0.02 * y'
  []
  [disp_x]
    type = FunctionIC
    variable = disp_x
    function = '1e-3 * x'
  []
  [disp_y]
    type = FunctionIC
    variable = disp_y
    function = '-1e-3 * (y + 1000)'
  []
[]

[Kernels]
  [diffusion]
    type = Diffusion
    variable = T
  []
[]

[Physics/SolidMechanics/QuasiStatic/all]
  add_variables = true
  strain = SMALL
  incremental = true
  temperature = T
  eigenstrain_names = thermal_expansion
[]

[BCs]
  [left_T]
    type = DirichletBC
    variable = T
    boundary = left
    value = 650
  []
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
  [top_y]
    type = FunctionDirichletBC
    variable = disp_y
    boundary = top
    function = '-5e-3 * t * x'
  []
[]

[Materials]
  [youngs_modulus]
    type = DerivativeParsedMaterial
    property_name = youngs_modulus
    expression = '1e3 * (1 - 1e-3 * (T - 600))'
    coupled_variables = T
  []
  [poissons_ratio]
    type = GenericConstantMaterial
    prop_names = poissons_ratio
    prop_values = 0.3
  []
  [elasticity_tensor]
    type = ComputeVariableIsotropicElasticityTensor
    youngs_modulus = youngs_modulus
    poissons_ratio = poissons_ratio
    args = T
  []
  [thermal_expansion]
    type = ComputeThermalExpansionEigenstrain
    temperature = T
    thermal_expansion_coeff = 1e-5
    stress_free_temperature = 600
    eigenstrain_name = thermal_expansion
  []
  [stress]
    type = ComputeMultipleInelasticStress
    inelastic_models = 'creep plasticity'
    temperature = T
  []
  [creep]
    type = PowerLawCreepStressUpdate
    temperature = T
    coefficient = 1e2
    n_exponent = 2
    activation_energy = 8e4
    gas_constant = 8.314
  []
  [plasticity]
    type = IsotropicPlasticityStressUpdate
    temperature = T
    # The yield stress function is evaluated with the temperature as its time argument
    yield_stress_function = '1 - 1e-3 * (t - 600)'
    hardening_constant = 10
  []
  [temperature_dependent_hardening]
    type = TemperatureDependentHardeningStressUpdate
    # Distinguishes its properties from those of plasticity
    base_name = tdh
    temperature = T
    hardening_functions = 'hardening_600 hardening_800'
    temperatures = '600 800'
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
  solve_type = NEWTON
  num_steps = 1
[]
