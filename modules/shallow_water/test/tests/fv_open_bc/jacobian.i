# Jacobian test of the open boundary conditions. The state is smooth, wet and subcritical with
# nonzero momentum in both directions over a sloping bed, so that every term of the ghost states
# contributes.

g = 9.81

[GlobalParams]
  hu = hu
  hv = hv
  gravity = ${g}
  bathymetry = b_fn
[]

[Mesh]
  type = GeneratedMesh
  dim = 2
  nx = 3
  ny = 3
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
  [b_fn]
    type = ParsedFunction
    expression = '0.1 * x + 0.05 * y^2'
  []
  [h_fn]
    type = ParsedFunction
    expression = '1 + 0.1 * sin(3 * x) * cos(2 * y)'
  []
  [hu_fn]
    type = ParsedFunction
    expression = '0.3 + 0.1 * cos(2 * x + y)'
  []
  [hv_fn]
    type = ParsedFunction
    expression = '-0.2 + 0.1 * sin(x - 2 * y)'
  []
  [stage_fn]
    type = ParsedFunction
    expression = '1.2 + 0.05 * y'
  []
  [discharge_fn]
    type = ParsedFunction
    expression = '0.4 + 0.1 * y'
  []
[]

[FVICs]
  [h]
    type = FVFunctionIC
    variable = h
    function = h_fn
  []
  [hu]
    type = FVFunctionIC
    variable = hu
    function = hu_fn
  []
  [hv]
    type = FVFunctionIC
    variable = hv
    function = hv_fn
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
  [discharge]
    type = SWEFVStageDischargeBC
    variable = h
    boundary = left
    discharge = discharge_fn
  []
  [stage]
    type = SWEFVStageDischargeBC
    variable = h
    boundary = right
    stage = stage_fn
  []
  [outflow]
    type = SWEFVOutflowBC
    variable = h
    boundary = top
  []
  [wall]
    type = SWEFVWallBC
    variable = h
    boundary = bottom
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
  dt = 0.01
  num_steps = 1
  petsc_options_iname = '-pc_type'
  petsc_options_value = 'lu'
[]
