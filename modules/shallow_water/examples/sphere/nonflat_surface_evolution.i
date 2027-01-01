# Gravity waves on a sphere: a local elevation of the free surface over a non-flat bed collapses
# and radiates waves around the sphere. The momentum is a Cartesian vector (hu, hv, hw) tangent to
# the surface.

[GlobalParams]
  hu = hu
  hv = hv
  hw = hw
[]

[Mesh]
  [sphere]
    type = SphereSurfaceMeshGenerator
    radius = 1
    depth = 5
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
  [b_fn]
    type = ParsedFunction
    expression = '0.03 * (x^2 - y^2) + 0.02 * z'
  []
  # level surface with a local elevation
  [h_fn]
    type = ParsedFunction
    expression = '1 + 0.05 * exp(-40 * ((x - 0.7)^2 + (y + 0.2)^2 + z^2)) - b_fn'
    symbol_names = 'b_fn'
    symbol_values = 'b_fn'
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
  [dt]
    type = SWECFLTimeStepSize
    h = h
  []
  [volume]
    type = ElementIntegralVariablePostprocessor
    variable = h
  []
[]

[Executioner]
  type = Transient
  [TimeIntegrator]
    type = ExplicitSSPRungeKutta
    order = 2
  []
  # the waves, with a speed of sqrt(g h) = 3.1, travel around the sphere once
  end_time = 2
  [TimeStepper]
    type = PostprocessorDT
    postprocessor = dt
  []
[]

[Outputs]
  exodus = true
  csv = true
  print_linear_residuals = false
[]
