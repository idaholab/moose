# A closed loop with a shaft-connected pump, a motor and a shaft, used to test writing a checkpoint
# and restarting from it. The initial conditions are set on the command line when the checkpoint is
# written, and are omitted when restarting.

[GlobalParams]
  A = 1e-2
  A_ref = 1e-2
  f = 100
  scaling_factor_1phase = '0.04 0.04 0.04e-5'
  closures = simple_closures
  fp = fp
[]

[FluidProperties]
  [fp]
    type = IdealGasFluidProperties
  []
[]

[Closures]
  [simple_closures]
    type = Closures1PhaseSimple
  []
[]

[Functions]
  [head_fcn]
    type = PiecewiseLinear
    data_file = ../../components/shaft_connected_pump_1phase/semiscale_head_data.csv
    format = columns
  []
  [torque_fcn]
    type = PiecewiseLinear
    data_file = ../../components/shaft_connected_pump_1phase/semiscale_torque_data.csv
    format = columns
  []
[]

[ActionComponents]
  [pump]
    type = ShaftConnectedPump1Phase
    inlet = 'pipe:out'
    outlet = 'pipe:in'
    position = '0 0 0'
    scaling_factor_rhoEV = 1e-5
    volume = 0.3
    inertia_coeff = '1 1 1 1'
    inertia_const = 1.61397
    omega_rated = 314
    speed_cr_I = 1e12
    speed_cr_fr = 0
    torque_rated = 47.1825
    volumetric_rated = 1
    head_rated = 58.52
    tau_fr_coeff = '0 0 9.084 0'
    tau_fr_const = 0
    head = head_fcn
    torque_hydraulic = torque_fcn
    density_rated = 124.2046
  []

  [pipe]
    type = FlowChannel1Phase
    position = '0.6096 0 0'
    orientation = '1 0 0'
    length = 10
    n_elems = 20
  []

  [motor]
    type = ShaftConnectedMotor
    inertia = 2
    torque = 47
  []

  [shaft]
    type = Shaft
    connected_components = 'motor pump'
  []
[]

[Postprocessors]
  [p_pipe]
    type = ElementAverageValue
    block = 'pipe'
    variable = p
    execute_on = 'initial timestep_end'
  []
  [vel_pipe]
    type = ElementAverageValue
    block = 'pipe'
    variable = vel
    execute_on = 'initial timestep_end'
  []
  [p_pump]
    type = ElementAverageValue
    block = 'pump'
    variable = p
    execute_on = 'initial timestep_end'
  []
  [T_pump]
    type = ElementAverageValue
    block = 'pump'
    variable = T
    execute_on = 'initial timestep_end'
  []
  [omega]
    type = ScalarVariable
    variable = shaft:omega
    execute_on = 'initial timestep_end'
  []
[]

[Preconditioning]
  [SMP_PJFNK]
    type = SMP
    full = true
  []
[]

[Executioner]
  type = Transient
  scheme = 'implicit-euler'

  dt = 1e-2
  num_steps = 3
  abort_on_solve_fail = true

  solve_type = 'NEWTON'
  line_search = 'basic'
  petsc_options_iname = '-pc_type'
  petsc_options_value = ' lu'
  nl_rel_tol = 1e-8
  nl_abs_tol = 1e-6
  nl_max_its = 15

  l_tol = 1e-4
  l_max_its = 10

  [Quadrature]
    type = GAUSS
    order = SECOND
  []
[]

[Outputs]
  csv = true
[]
