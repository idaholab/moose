# Dry-bed dam break benchmark (Ritter, 1892).
#
# A dam at x0 separates still water of depth h_l (left) from a dry flat bed (right). After the dam
# is removed a single rarefaction connects the undisturbed water to the wet-dry front, which
# advances at twice the wave speed c_l = sqrt(g h_l). The exact solution is self-similar in
# xi = (x - x0) / t,
#   h = (2 c_l - xi)^2 / (9 g), u = 2 / 3 (c_l + xi) for -c_l < xi < 2 c_l,
# with h = h_l, u = 0 to the left and h = 0 to the right. It is used both as the initial condition
# and as the reference for the L1 errors.

g = 9.81
h_l = 1
x0 = 0.5

# Courant number of the time step with respect to the fastest wave, the front speed 2 c_l,
# rounded up
courant = 0.5
wave_speed = 6.3

flux = hllc
limiter = upwind

[GlobalParams]
  hu = hu
  hv = hv
[]

[Mesh]
  type = GeneratedMesh
  dim = 1
  nx = 50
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
  [h_exact]
    type = ParsedFunction
    expression = 'xi := (x - ${x0}) / max(t, 1e-12);
                  c_l := sqrt(${g} * ${h_l});
                  if(xi < -c_l, ${h_l}, if(xi < 2 * c_l, (2 * c_l - xi)^2 / (9 * ${g}), 0))'
  []
  [hu_exact]
    type = ParsedFunction
    expression = 'xi := (x - ${x0}) / max(t, 1e-12);
                  c_l := sqrt(${g} * ${h_l});
                  if(xi < -c_l, 0,
                  if(xi < 2 * c_l, (2 * c_l - xi)^2 / (9 * ${g}) * 2 / 3 * (c_l + xi), 0))'
  []
[]

[FVICs]
  [h]
    type = FVFunctionIC
    variable = h
    function = h_exact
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
    gravity = ${g}
    flux = ${flux}
    limiter = ${limiter}
  []
[]

[FVBCs]
  [wall]
    type = SWEFVWallBC
    variable = h
    gravity = ${g}
    boundary = 'left right'
  []
[]

[Postprocessors]
  [dx]
    type = AverageElementSize
    execute_on = INITIAL
  []
  [dt]
    type = ScalePostprocessor
    value = dx
    scaling_factor = ${fparse courant / wave_speed}
    execute_on = INITIAL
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
[]

[Executioner]
  type = Transient
  # the front reaches the right wall at t = 0.08
  end_time = 0.05
  # refine the time step with the mesh at a fixed Courant number
  [TimeStepper]
    type = PostprocessorDT
    postprocessor = dt
  []
  # second-order strong stability preserving scheme, stable for the limited reconstruction at
  # Courant numbers up to 0.5
  [TimeIntegrator]
    type = ExplicitSSPRungeKutta
    order = 2
  []
  nl_abs_tol = 1e-10
  petsc_options_iname = '-pc_type'
  petsc_options_value = 'lu'
[]

[Outputs]
  csv = true
  execute_on = FINAL
  print_linear_residuals = false
[]
