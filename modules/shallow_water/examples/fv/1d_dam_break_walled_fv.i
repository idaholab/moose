# 1D dam break in a thin 2D strip with reflective walls, using the finite volume discretization
# with the HLLC flux and a limited linear reconstruction

[GlobalParams]
  hu = hu
  hv = hv
[]

[Mesh]
  type = GeneratedMesh
  dim = 2
  nx = 50
  ny = 3
  xmax = 1.0
  ymax = 0.1
[]

[Variables]
  [h]
    type = MooseVariableFVReal
  []
  [hu]
    type = MooseVariableFVReal
  []
  [hv]
    type = MooseVariableFVReal
  []
[]

[Functions]
  [h_fn]
    type = ParsedFunction
    expression = 'tanh((x-0.5)*20)*0.4+0.6'
  []
[]

[FVICs]
  [h]
    type = FVFunctionIC
    variable = h
    function = h_fn
  []
[]

[FVKernels]
  [time_h]
    type = FVTimeKernel
    variable = h
  []
  [time_hu]
    type = FVTimeKernel
    variable = hu
  []
  [time_hv]
    type = FVTimeKernel
    variable = hv
  []
  [flux]
    type = SWEFVFluxKernel
    variable = h
    limiter = venkatakrishnan
  []
[]

[FVBCs]
  [wall]
    type = SWEFVWallBC
    variable = h
    boundary = 'left right top bottom'
  []
[]

[Executioner]
  type = Transient
  dt = 1e-2
  num_steps = 100
  nl_abs_tol = 1e-12
  petsc_options_iname = '-pc_type'
  petsc_options_value = 'lu'
[]

[Outputs]
  exodus = true
  print_linear_residuals = false
[]
