# first_test.i with gap offsets on the primary and secondary sides given to
# ExplicitDynamicsContactConstraint as numbers. The constraints below replace the ones the
# ExplicitDynamicsContact action adds, which accepts offsets only as variables.
[GlobalParams]
  displacements = 'disp_x disp_y disp_z'
[]

[Mesh]
  [block_one]
    type = GeneratedMeshGenerator
    dim = 3
    nx = 2
    ny = 2
    nz = 2
    xmin = 4.5
    xmax = 5.5
    ymin = 4.5
    ymax = 5.5
    zmin = 0.0001
    zmax = 1.0001
    boundary_name_prefix = 'ball'
  []
  [block_two]
    type = GeneratedMeshGenerator
    dim = 3
    nx = 2
    ny = 2
    nz = 2
    xmin = 0.0
    xmax = 10
    ymin = 0.0
    ymax = 10
    zmin = -2
    zmax = 0
    boundary_name_prefix = 'base'
    boundary_id_offset = 10
  []
  [block_one_id]
    type = SubdomainIDGenerator
    input = block_one
    subdomain_id = 1
  []
  [block_two_id]
    type = SubdomainIDGenerator
    input = block_two
    subdomain_id = 2
  []
  [combine]
    type = MeshCollectionGenerator
    inputs = ' block_one_id block_two_id'
  []
  allow_renumbering = false
[]

[Variables]
  [disp_x]
  []
  [disp_y]
  []
  [disp_z]
  []
[]

[AuxVariables]
  [gap_rate]
  []
[]

[Kernels]
  [stress_x]
    type = DynamicStressDivergenceTensors
    variable = disp_x
    component = 0
    volumetric_locking_correction = true
    zeta = 0.04
  []
  [stress_y]
    type = DynamicStressDivergenceTensors
    variable = disp_y
    component = 1
    volumetric_locking_correction = true
    zeta = 0.04
  []
  [stress_z]
    type = DynamicStressDivergenceTensors
    variable = disp_z
    component = 2
    volumetric_locking_correction = true
    zeta = 0.04
  []
  [inertia_x]
    type = InertialForce
    variable = disp_x
  []
  [inertia_y]
    type = InertialForce
    variable = disp_y
  []
  [inertia_z]
    type = InertialForce
    variable = disp_z
  []
[]

[Functions]
  [dispz]
    type = ParsedFunction
    expression = if(t<1.0e3,-0.01*t,0)
  []
[]

[BCs]
  [z_front]
    type = FunctionDirichletBC
    variable = disp_z
    boundary = 'ball_front'
    function = dispz
    preset = false
  []
  [x_front]
    type = DirichletBC
    variable = disp_x
    boundary = 'ball_front'
    preset = false
    value = 0.0
  []
  [y_front]
    type = DirichletBC
    variable = disp_y
    boundary = 'ball_front'
    preset = false
    value = 0.0
  []
  [x_fixed]
    type = DirichletBC
    variable = disp_x
    boundary = 'base_back'
    preset = false
    value = 0.0
  []
  [y_fixed]
    type = DirichletBC
    variable = disp_y
    boundary = 'base_back'
    preset = false
    value = 0.0
  []
  [z_fixed]
    type = DirichletBC
    variable = disp_z
    boundary = 'base_back'
    preset = false
    value = 0.0
  []
[]

[Constraints]
  [contact_x]
    type = ExplicitDynamicsContactConstraint
    variable = disp_x
    primary_variable = disp_x
    component = 0
    boundary = base_front
    primary = base_front
    secondary = ball_back
    model = frictionless
    penalty = 1.0e3
    gap_rate = gap_rate
    secondary_gap_offset = -0.0006
    mapped_primary_gap_offset = -0.0004
  []
  [contact_y]
    type = ExplicitDynamicsContactConstraint
    variable = disp_y
    primary_variable = disp_y
    component = 1
    boundary = base_front
    primary = base_front
    secondary = ball_back
    model = frictionless
    penalty = 1.0e3
    gap_rate = gap_rate
    secondary_gap_offset = -0.0006
    mapped_primary_gap_offset = -0.0004
  []
  [contact_z]
    type = ExplicitDynamicsContactConstraint
    variable = disp_z
    primary_variable = disp_z
    component = 2
    boundary = base_front
    primary = base_front
    secondary = ball_back
    model = frictionless
    penalty = 1.0e3
    gap_rate = gap_rate
    secondary_gap_offset = -0.0006
    mapped_primary_gap_offset = -0.0004
  []
[]

[Materials]
  [elasticity_tensor_block_one]
    type = ComputeIsotropicElasticityTensor
    youngs_modulus = 1e3
    poissons_ratio = 0.0
    block = 1
  []
  [elasticity_tensor_block_two]
    type = ComputeIsotropicElasticityTensor
    youngs_modulus = 1e6
    poissons_ratio = 0.0
    block = 2
  []
  [strain_block]
    type = ComputeIncrementalStrain
    displacements = 'disp_x disp_y disp_z'
    implicit = false
  []
  [stress_block]
    type = ComputeFiniteStrainElasticStress
  []
  [density]
    type = GenericConstantMaterial
    prop_names = density
    prop_values = 1e4
  []
[]

[Executioner]
  type = Transient
  start_time = -0.01
  end_time = 0.05
  dt = 0.005
  timestep_tolerance = 1e-6

  [TimeIntegrator]
    type = CentralDifference
  []
[]

[Postprocessors]
  [disp_58z]
    type = NodalVariableValue
    nodeid = 1
    variable = disp_z
  []
[]

[Outputs]
  csv = true
[]
