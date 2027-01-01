# Lake at rest with the finite volume discretization.
#
# A flat free surface (eta = h + b = const) with zero momentum must remain at rest over variable
# bathymetry b. SWEFVFluxKernel and SWEFVWallBC balance the pressure flux against the bed slope
# term through the hydrostatic reconstruction, so no separate correction is needed.

# Command-line overrides for testing different configurations
surface = flat
bathymetry = bump

[GlobalParams]
  hu = hu
  hv = hv
  bathymetry = b
[]

[Mesh]
  type = GeneratedMesh
  dim = 2
  nx = 20
  ny = 20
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
  [eta]
    type = MooseVariableFVReal
  []
[]

[Functions]
  [flat_bathymetry]
    type = ConstantFunction
    value = 0
  []
  [bump_bathymetry]
    type = ParsedFunction
    expression = '0.1*exp(-100*((x-0.5)^2 + (y-0.5)^2))'
  []

  [flat_surface]
    type = ConstantFunction
    value = 1
  []
  [bump_surface]
    type = ParsedFunction
    expression = '1 + 0.1*exp(-100*((x-0.5)^2 + (y-0.5)^2))'
  []

  [h_fn]
    type = ParsedFunction
    expression = 'max(eta - bed, 0)'
    symbol_names = 'eta bed'
    symbol_values = '${surface}_surface ${bathymetry}_bathymetry'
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
    function = ${bathymetry}_bathymetry
  []
[]

[AuxKernels]
  [eta]
    type = ParsedAux
    variable = eta
    expression = 'h + b'
    coupled_variables = 'h b'
    execute_on = 'INITIAL TIMESTEP_END'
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
    boundary = 'left right top bottom'
  []
[]

[Postprocessors]
  [min_eta]
    type = ElementExtremeValue
    variable = eta
    value_type = min
    execute_on = 'INITIAL TIMESTEP_END'
  []
  [max_eta]
    type = ElementExtremeValue
    variable = eta
    value_type = max
    execute_on = 'INITIAL TIMESTEP_END'
  []
  [eta_range]
    type = DifferencePostprocessor
    value1 = max_eta
    value2 = min_eta
    execute_on = 'INITIAL TIMESTEP_END'
  []
  [max_abs_hu]
    type = ElementExtremeFunctorValue
    functor = hu
    value_type = max_abs
    execute_on = 'INITIAL TIMESTEP_END'
  []
  [max_abs_hv]
    type = ElementExtremeFunctorValue
    functor = hv
    value_type = max_abs
    execute_on = 'INITIAL TIMESTEP_END'
  []
[]

[Executioner]
  type = Transient
  dt = 1e-2
  num_steps = 10
  nl_abs_tol = 1e-12
  petsc_options_iname = '-pc_type'
  petsc_options_value = 'lu'
[]

[Outputs]
  file_base = still_water_fv_${surface}_on_${bathymetry}
  csv = true
  print_linear_residuals = false
[]
