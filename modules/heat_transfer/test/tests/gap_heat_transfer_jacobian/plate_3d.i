[GlobalParams]
  displacements = 'disp_x disp_y disp_z'
[]

[Mesh]
  [left]
    type = GeneratedMeshGenerator
    dim = 3
    nx = 1
    ny = 1
    nz = 1
    xmin = 0
    xmax = 0.4
    ymin = 0
    ymax = 1
    zmin = 0
    zmax = 1
  []
  [left_names]
    type = RenameBoundaryGenerator
    input = left
    old_boundary = '0 1 2 3 4 5'
    new_boundary = 'left_bottom left_back left_gap left_front left_outer left_top'
  []
  [left_id]
    type = SubdomainIDGenerator
    input = left_names
    subdomain_id = 1
  []
  [right]
    type = GeneratedMeshGenerator
    dim = 3
    nx = 1
    ny = 1
    nz = 1
    xmin = 0.6
    xmax = 1
    ymin = 0
    ymax = 1
    zmin = 0
    zmax = 1
    boundary_id_offset = 100
  []
  [right_names]
    type = RenameBoundaryGenerator
    input = right
    old_boundary = '100 101 102 103 104 105'
    new_boundary = 'right_bottom right_back right_outer right_front right_gap right_top'
  []
  [right_id]
    type = SubdomainIDGenerator
    input = right_names
    subdomain_id = 2
  []
  [combine]
    type = MeshCollectionGenerator
    inputs = 'left_id right_id'
  []
  displacements = 'disp_x disp_y disp_z'
[]

[Variables]
  [temperature]
  []
  [disp_x]
    initial_condition = 0.01
  []
  [disp_y]
    initial_condition = 0.02
  []
  [disp_z]
    initial_condition = -0.01
  []
  [conductivity_argument]
    initial_condition = 2
  []
[]

[ICs]
  [temperature]
    type = FunctionIC
    variable = temperature
    function = '400 + 50*x + 0.003*y - 0.002*z'
  []
[]

[Kernels]
  [temperature]
    type = HeatConduction
    variable = temperature
    use_displaced_mesh = false
  []
  [disp_x]
    type = Reaction
    variable = disp_x
    use_displaced_mesh = false
  []
  [disp_y]
    type = Reaction
    variable = disp_y
    use_displaced_mesh = false
  []
  [disp_z]
    type = Reaction
    variable = disp_z
    use_displaced_mesh = false
  []
  [conductivity_argument]
    type = Reaction
    variable = conductivity_argument
    use_displaced_mesh = false
  []
[]

[Functions]
  [gap_conductivity]
    type = ParsedFunction
    expression = 't + x'
  []
[]

[Materials]
  [heat]
    type = HeatConductionMaterial
    thermal_conductivity = 2
  []
[]

[ThermalContact]
  [gap]
    type = GapHeatTransfer
    variable = temperature
    primary = right_gap
    secondary = left_gap
    quadrature = true
    gap_conductivity = 3
    gap_conductivity_function = gap_conductivity
    gap_conductivity_function_variable = conductivity_argument
    emissivity_primary = 0.7
    emissivity_secondary = 0.8
  []
[]

[Preconditioning]
  [full]
    type = SMP
    full = true
  []
[]

[Executioner]
  type = Steady
  solve_type = NEWTON
[]

[Outputs]
[]
