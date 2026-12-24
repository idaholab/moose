# Lake at rest on a sphere. The water surface eta = h + b is level over a non-flat bed and the
# water is at rest; the scheme must keep the momentum at round-off. The momentum is a Cartesian
# vector (hu, hv, hw) tangent to the surface.

depth = 3
bathymetry = bump

[GlobalParams]
  hu = hu
  hv = hv
  hw = hw
[]

[Mesh]
  [sphere]
    type = SphereSurfaceMeshGenerator
    radius = 1
    depth = ${depth}
  []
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
  [hw]
    type = MooseVariableFVReal
  []
[]

[AuxVariables]
  [b]
    type = MooseVariableFVReal
  []
  [eta]
    type = MooseVariableFVReal
  []
[]

[Functions]
  # single bump near (1, 0, 0)
  [bump]
    type = ParsedFunction
    expression = '0.05 * exp(-25 * ((x - 1)^2 + y^2 + z^2))'
  []
  # zonal ridge with a local bump
  [rough]
    type = ParsedFunction
    expression = '0.03 * (x^2 - y^2) + 0.04 * exp(-30 * ((x - 0.6)^2 + (y - 0.1)^2 + (z - 0.1)^2)) + 0.03'
  []
  [h_fn]
    type = ParsedFunction
    expression = '1 - b_fn'
    symbol_names = 'b_fn'
    symbol_values = '${bathymetry}'
  []
[]

[FVICs]
  [h]
    type = FVFunctionIC
    variable = h
    function = h_fn
  []
  [b]
    type = FVFunctionIC
    variable = b
    function = ${bathymetry}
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
  [time_hw]
    type = FVTimeKernel
    variable = hw
  []
  [flux]
    type = SWEFVFluxKernel
    variable = h
    bathymetry = b
  []
[]

[AuxKernels]
  [eta]
    type = ParsedAux
    variable = eta
    expression = 'h + b'
    coupled_variables = 'h b'
  []
[]

[Postprocessors]
  [eta_min]
    type = ElementExtremeValue
    variable = eta
    value_type = min
  []
  [eta_max]
    type = ElementExtremeValue
    variable = eta
    value_type = max
  []
  [hu_max]
    type = ElementExtremeValue
    variable = hu
    value_type = max_abs
  []
  [hv_max]
    type = ElementExtremeValue
    variable = hv
    value_type = max_abs
  []
  [hw_max]
    type = ElementExtremeValue
    variable = hw
    value_type = max_abs
  []
[]

[Executioner]
  type = Transient
  # explicit steps advance the solution even though the initial residual is at round-off
  [TimeIntegrator]
    type = ExplicitSSPRungeKutta
    order = 2
  []
  # about half the CFL limit of the finer mesh for the gravity wave speed sqrt(g h) = 3.1
  dt = 0.005
  num_steps = 10
[]

[Outputs]
  csv = true
  execute_on = FINAL
[]
