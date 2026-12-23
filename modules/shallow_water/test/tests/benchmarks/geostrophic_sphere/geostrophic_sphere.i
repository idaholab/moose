# Steady zonal geostrophic flow on a rotating sphere, test case 2 of Williamson et al., J. Comput.
# Phys. 102 (1992), in nondimensional form on the unit sphere with the rotation axis along z.
#
# The velocity is a solid body rotation about z with the equatorial speed u0, u = u0 (-y, x, 0),
# and the depth
#   h = h0 - (omega u0 + u0^2 / 2) z^2 / g
# balances the Coriolis and centrifugal forces of that flow, so the state is an exact steady
# solution. With the values below the depth falls from 2 at the equator to 1 at the poles and the
# Froude number reaches 0.7, so both forces and the advection of momentum matter. The L1 errors measure how far the discrete solution drifts from it. The momentum is a
# Cartesian vector (hu, hv, hw) tangent to the sphere.

g = 1
h0 = 2
u0 = 1
omega = 0.5

# number of bisections of the icosahedron
depth = 3
limiter = upwind

[GlobalParams]
  hu = hu
  hv = hv
  hw = hw
  gravity = ${g}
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

[Functions]
  # The cell centroids lie inside the unit sphere, so the positions are projected onto it
  [h_exact]
    type = ParsedFunction
    expression = '${h0} - (${omega} * ${u0} + ${u0}^2 / 2) * z^2 / (x^2 + y^2 + z^2) / ${g}'
  []
  [hu_exact]
    type = ParsedFunction
    expression = '-h_exact * ${u0} * y / sqrt(x^2 + y^2 + z^2)'
    symbol_names = 'h_exact'
    symbol_values = 'h_exact'
  []
  [hv_exact]
    type = ParsedFunction
    expression = 'h_exact * ${u0} * x / sqrt(x^2 + y^2 + z^2)'
    symbol_names = 'h_exact'
    symbol_values = 'h_exact'
  []
[]

[FVICs]
  [h]
    type = FVFunctionIC
    variable = h
    function = h_exact
  []
  [hu]
    type = FVFunctionIC
    variable = hu
    function = hu_exact
  []
  [hv]
    type = FVFunctionIC
    variable = hv
    function = hv_exact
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
    limiter = ${limiter}
  []
  [coriolis_hu]
    type = SWEFVCoriolisSource
    variable = hu
    rotation_vector = '0 0 ${omega}'
  []
  [coriolis_hv]
    type = SWEFVCoriolisSource
    variable = hv
    rotation_vector = '0 0 ${omega}'
  []
  [coriolis_hw]
    type = SWEFVCoriolisSource
    variable = hw
    rotation_vector = '0 0 ${omega}'
  []
[]

[Postprocessors]
  [dx]
    type = AverageElementSize
    execute_on = INITIAL
  []
  [dt]
    type = SWECFLTimeStepSize
    h = h
  []
  [l1_h]
    type = ElementL1Error
    variable = h
    function = h_exact
  []
  [l1_hu]
    type = ElementL1Error
    variable = hu
    function = hu_exact
  []
  [l1_hw]
    type = ElementL1Error
    variable = hw
    function = 0
  []
[]

[Executioner]
  type = Transient
  [TimeIntegrator]
    type = ExplicitSSPRungeKutta
    order = 2
  []
  # the flow covers half a radian, across several cells of the coarsest mesh
  end_time = 0.5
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
