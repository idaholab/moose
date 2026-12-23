# Decay of a uniform flow over a flat bed by Manning friction.
#
# The state is uniform, so the fluxes vanish and are left out. The depth h stays constant and the
# momentum q = (hu, hv) obeys the ordinary differential equation
#   dq/dt = -k |q| q,  k = g n^2 / h^(7/3),
# whose solution keeps the direction of q and has the magnitude
#   |q|(t) = |q0| / (1 + k |q0| t).
# Here k = 0.024525 and |q0| = sqrt(1.25), so that at t = 1 the momentum is q0 / 1.0274198,
# i.e. hu = 0.973312 and hv = 0.486656, up to the first-order error of the implicit Euler steps.
#
# The time step limit is cfl * dx / (|q| / h + sqrt(g h)) with the cell size dx = 0.25, which is
# 0.029619 for the exact state at t = 1.

g = 9.81
n = 0.05

[GlobalParams]
  h = h
  hu = hu
  hv = hv
  gravity = ${g}
[]

[Mesh]
  type = GeneratedMesh
  dim = 1
  nx = 4
[]

[Variables]
  [h]
    type = MooseVariableFVReal
    initial_condition = 1
  []
  [hu]
    type = MooseVariableFVReal
    initial_condition = 1
  []
  [hv]
    type = MooseVariableFVReal
    initial_condition = 0.5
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
    manning_coefficient = ${n}
  []
  [friction_hv]
    type = SWEFVFrictionSource
    variable = hv
    manning_coefficient = ${n}
  []
[]

[Postprocessors]
  [hu_avg]
    type = ElementAverageValue
    variable = hu
  []
  [hv_avg]
    type = ElementAverageValue
    variable = hv
  []
  [cfl_dt]
    type = SWECFLTimeStepSize
    cfl = 0.5
  []
[]

[Executioner]
  type = Transient
  solve_type = NEWTON
  dt = 0.01
  end_time = 1
  nl_abs_tol = 1e-12
  petsc_options_iname = '-pc_type'
  petsc_options_value = 'lu'
[]

[Outputs]
  csv = true
  execute_on = FINAL
  print_linear_residuals = false
[]
