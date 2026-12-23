# Jacobian of SWEFVFrictionSource for a non-uniform state. The Manning coefficient is far larger
# than for any physical bed so that the friction terms are of the same magnitude as the time
# derivative terms in the Jacobian.

[GlobalParams]
  h = h
  hu = hu
  hv = hv
[]

[Mesh]
  type = GeneratedMesh
  dim = 2
  nx = 2
  ny = 2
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
    expression = '1 + 0.4 * x + 0.2 * y'
  []
  [hu_fn]
    type = ParsedFunction
    expression = '0.5 + 0.6 * x - 0.3 * y'
  []
  [hv_fn]
    type = ParsedFunction
    expression = '-0.4 + 0.2 * x + 0.5 * y'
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
  [friction_hu]
    type = SWEFVFrictionSource
    variable = hu
    manning_coefficient = 0.3
  []
  [friction_hv]
    type = SWEFVFrictionSource
    variable = hv
    manning_coefficient = 0.3
  []
[]

[Executioner]
  type = Transient
  solve_type = NEWTON
  dt = 1
  num_steps = 1
  petsc_options_iname = '-pc_type'
  petsc_options_value = 'lu'
[]
