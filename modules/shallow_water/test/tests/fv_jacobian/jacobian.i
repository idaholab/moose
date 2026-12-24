# Jacobian test of SWEFVFluxKernel and SWEFVWallBC: a smooth wet state with nonzero momentum in
# both directions over a non-constant bed. The flow is subcritical on the left of the domain and
# supercritical on the right, so both branches of the wave speed estimates are exercised.

flux = hllc
limiter = upwind

[GlobalParams]
  hu = hu
  hv = hv
  bathymetry = b
  flux = ${flux}
[]

[Mesh]
  type = GeneratedMesh
  dim = 2
  nx = 4
  ny = 4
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

[AuxVariables]
  [b]
    type = MooseVariableFVReal
  []
[]

[Functions]
  [b_fn]
    type = ParsedFunction
    expression = '0.2 * x + 0.1 * sin(3 * y) + 0.15 * x * y'
  []
  [h_fn]
    type = ParsedFunction
    expression = '1 + 0.3 * sin(2 * x + 1) * cos(3 * y)'
  []
  # the wave speed sqrt(g h) is about 3, the velocity ranges from about 0.5 to 5
  [hu_fn]
    type = ParsedFunction
    expression = '0.5 + 4 * x^2 + 0.3 * sin(4 * y)'
  []
  [hv_fn]
    type = ParsedFunction
    expression = '-0.4 + 0.5 * cos(3 * x) + 0.6 * y'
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
  [b]
    type = FVFunctionIC
    variable = b
    function = b_fn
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
    limiter = ${limiter}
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
  dt = 0.01
  num_steps = 1
  petsc_options_iname = '-pc_type'
  petsc_options_value = 'lu'
[]
