# 1D dam break between reflective walls with the finite volume discretization and the HLLC flux.
# The initial condition, mesh and time step match 1d_dam_break_walled_HLLC.i.

N = 50

[GlobalParams]
  hu = hu
  hv = hv
  flux = hllc
[]

[Mesh]
  type = GeneratedMesh
  dim = 1
  nx = ${N}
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
    expression = 'if(x < 0.5, 1.0, 0.5)'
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
  []
[]

[FVBCs]
  [wall]
    type = SWEFVWallBC
    variable = h
    boundary = 'left right'
  []
[]

[VectorPostprocessors]
  [h_profile]
    type = LineValueSampler
    start_point = '${fparse 0.5/N} 0 0'
    end_point = '${fparse 1-0.5/N} 0 0'
    num_points = ${N}
    sort_by = x
    variable = h
  []
[]

[Executioner]
  type = Transient
  dt = 1e-3
  num_steps = 50
  nl_abs_tol = 1e-12
  petsc_options_iname = '-pc_type'
  petsc_options_value = 'lu'
[]

[Outputs]
  print_linear_residuals = false
  csv = true
  execute_on = 'FINAL'
[]
