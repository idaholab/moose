# Heat conduction on a curved displaced mesh; checks the temperature-displacement Jacobian
[Mesh]
  [gen]
    type = GeneratedMeshGenerator
    dim = 3
    xmin = 1
    xmax = 2
  []
  displacements = 'disp_x disp_y disp_z'
[]

[Variables]
  [T]
  []
  [disp_x]
  []
  [disp_y]
  []
  [disp_z]
  []
[]

[ICs]
  [T]
    type = FunctionIC
    variable = T
    function = 'x*x*y + 2*y*z + z*z*x + 3*x'
  []
  [disp_x]
    type = FunctionIC
    variable = disp_x
    function = '0.1*x*y + 0.05*z + 0.02*x*x'
  []
  [disp_y]
    type = FunctionIC
    variable = disp_y
    function = '0.1*x*z - 0.05*y + 0.03*x'
  []
  [disp_z]
    type = FunctionIC
    variable = disp_z
    function = '0.1*y - 0.04*x*x + 0.05*x*z'
  []
[]

[Kernels]
  [heat]
    type = HeatConduction
    variable = T
  []
  [disp_x]
    type = Diffusion
    variable = disp_x
  []
  [disp_y]
    type = Diffusion
    variable = disp_y
  []
  [disp_z]
    type = Diffusion
    variable = disp_z
  []
[]

[Materials]
  [k]
    type = GenericConstantMaterial
    prop_names = thermal_conductivity
    prop_values = 2
  []
[]

[Executioner]
  type = Steady
  solve_type = NEWTON
[]
