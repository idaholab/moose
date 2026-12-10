[GlobalParams]
  displacements = 'disp_x disp_y'
[]

[Mesh]
  coord_type = RZ
  [inner]
    type = GeneratedMeshGenerator
    dim = 2
    nx = 1
    ny = 1
    xmin = 0.8
    xmax = 1
    ymin = 0
    ymax = 1
    boundary_name_prefix = inner
  []
  [outer]
    type = GeneratedMeshGenerator
    dim = 2
    nx = 1
    ny = 1
    xmin = 1.2
    xmax = 1.4
    ymin = 0
    ymax = 1
    boundary_name_prefix = outer
    boundary_id_offset = 10
  []
  [combine]
    type = CombinerGenerator
    inputs = 'inner outer'
  []
  displacements = 'disp_x disp_y'
[]

[Variables]
  [temperature]
  []
  [disp_x]
    initial_condition = 0.01
  []
  [disp_y]
    initial_condition = -0.02
  []
[]

[ICs]
  [temperature]
    type = FunctionIC
    variable = temperature
    function = '400 + 50*x + 0.003*y'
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
    primary = outer_left
    secondary = inner_right
    quadrature = true
    gap_conductivity = 3
    emissivity_primary = 0.7
    emissivity_secondary = 0.8
    gap_geometry_type = CYLINDER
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