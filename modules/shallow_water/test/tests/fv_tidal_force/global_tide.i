# Tides of a global ocean of uniform depth on the rotating Earth, driven by the tide-generating
# forces of the Sun and the Moon, on a coarse mesh over half a day. See
# examples/tidal_force/global_tide.i for the full setup.

# mean radius of the Earth
radius = 6.371e6
# uniform depth of the ocean at rest, about the mean depth of the oceans
depth = 4000

# The simulation time is in the unit time_unit, which is seconds_per_time_unit seconds long. The
# standard gravity and the sidereal rotation rate of the Earth are converted to it.
time_unit = s
seconds_per_time_unit = 1
g = ${fparse 9.81 * seconds_per_time_unit^2}
omega = ${fparse 7.292115e-5 * seconds_per_time_unit}

[GlobalParams]
  h = h
  hu = hu
  hv = hv
  hw = hw
  gravity = ${g}
  rotation_vector = '0 0 ${omega}'
  time_unit = ${time_unit}
  start_datetime = '2025-09-08 17:00'
  # Mountain Daylight Time
  utc_offset = -6
[]

[Mesh]
  [sphere]
    type = SphereSurfaceMeshGenerator
    radius = ${radius}
    depth = 2
  []
[]

[Variables]
  [h]
    type = MooseVariableFVReal
    initial_condition = ${depth}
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
  # elevation of the free surface above its level at rest
  [eta]
    type = MooseVariableFVReal
  []
[]

[AuxKernels]
  [eta]
    type = ParsedAux
    variable = eta
    expression = 'h - ${depth}'
    coupled_variables = 'h'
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
  []
  [coriolis_hu]
    type = SWEFVCoriolisSource
    variable = hu
  []
  [coriolis_hv]
    type = SWEFVCoriolisSource
    variable = hv
  []
  [coriolis_hw]
    type = SWEFVCoriolisSource
    variable = hw
  []
  [tide_hu]
    type = SWEFVTidalForce
    variable = hu
  []
  [tide_hv]
    type = SWEFVTidalForce
    variable = hv
  []
  [tide_hw]
    type = SWEFVTidalForce
    variable = hw
  []
[]

[Postprocessors]
  [dt]
    type = SWECFLTimeStepSize
  []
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
[]

[Executioner]
  type = Transient
  [TimeIntegrator]
    type = ExplicitSSPRungeKutta
    order = 2
  []
  # half a day, about one period of the semidiurnal tide
  end_time = ${fparse 43200 / seconds_per_time_unit}
  [TimeStepper]
    type = PostprocessorDT
    postprocessor = dt
  []
[]

[Outputs]
  csv = true
  execute_on = FINAL
  print_linear_residuals = false
[]
