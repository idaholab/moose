# Flow channels, volume junctions, a heat structure and heat transfer action components, used to
# test writing a checkpoint and restarting from it. The initial conditions are set on the command
# line when the checkpoint is written, and are omitted when restarting.

[GlobalParams]
  closures = simple_closures
[]

[FluidProperties]
  [eos]
    type = StiffenedGasFluidProperties
    gamma = 2.35
    q = -1167e3
    q_prime = 0
    p_inf = 1.e9
    cv = 1816
  []
[]

[Closures]
  [simple_closures]
    type = Closures1PhaseSimple
  []
[]

[SolidProperties]
  [mat1]
    type = ThermalFunctionSolidProperties
    k = 16
    cp = 356.
    rho = 6.551400E+03
  []
[]

[Functions]
  [Ts_init]
    type = ParsedFunction
    expression = '2*sin(x*pi)+507'
  []
[]

[ActionComponents]
  [pipe1]
    type = FlowChannel1Phase
    fp = eos
    position = '0 0 0'
    orientation = '1 0 0'
    length = 1
    n_elems = 5
    A = 1.907720E-04
    D_h = 1.698566E-02
    f = 0.1
  []

  [jct1]
    type = VolumeJunction1Phase
    connections = 'pipe1:out pipe2:in'
    position = '1 0 0'
    volume = 1e-5
  []

  [pipe2]
    type = FlowChannel1Phase
    fp = eos
    position = '1 0 0'
    orientation = '1 0 0'
    length = 1
    n_elems = 5
    A = 1.907720E-04
    D_h = 1.698566E-02
    f = 0.1
  []

  [jct2]
    type = VolumeJunction1Phase
    connections = 'pipe2:out pipe3:in'
    position = '2 0 0'
    volume = 1e-5
  []

  [pipe3]
    type = FlowChannel1Phase
    fp = eos
    position = '2 0 0'
    orientation = '1 0 0'
    length = 1
    n_elems = 5
    A = 1.907720E-04
    D_h = 1.698566E-02
    f = 0.1
  []

  [hs]
    type = HeatStructureCylindrical
    position = '1 0.01 0'
    orientation = '1 0 0'
    length = 1
    n_elems = 5
    names = '0'
    n_part_elems = 1
    solid_properties = 'mat1'
    solid_properties_T_ref = '300'
    widths = 0.1
  []

  [temp_outside]
    type = HSBoundarySpecifiedTemperature
    hs = hs
    boundary = hs:outer
    T = Ts_init
  []

  [inlet]
    type = InletVelocityTemperature1Phase
    input = 'pipe1:in'
    T = 507
    vel = 1
  []
  [outlet]
    type = Outlet1Phase
    input = 'pipe3:out'
    p = 6e6
  []

  [hx]
    type = HeatTransferFromHeatStructure1Phase
    flow_channel = pipe2
    hs = hs
    hs_side = outer
    Hw = 1e4
  []
[]

[Postprocessors]
  [p_pipe1]
    type = ElementAverageValue
    block = 'pipe1'
    variable = p
    execute_on = 'initial timestep_end'
  []
  [T_pipe2]
    type = ElementAverageValue
    block = 'pipe2'
    variable = T
    execute_on = 'initial timestep_end'
  []
  [vel_pipe3]
    type = ElementAverageValue
    block = 'pipe3'
    variable = vel
    execute_on = 'initial timestep_end'
  []
  [p_jct1]
    type = ElementAverageValue
    block = 'jct1'
    variable = p
    execute_on = 'initial timestep_end'
  []
  [T_jct2]
    type = ElementAverageValue
    block = 'jct2'
    variable = T
    execute_on = 'initial timestep_end'
  []
  [T_hs]
    type = ElementAverageValue
    block = 'hs:0'
    variable = T_solid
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
  scheme = 'bdf2'

  dt = 0.01
  num_steps = 5
  abort_on_solve_fail = true

  solve_type = 'newton'
  line_search = 'basic'
  nl_rel_tol = 1e-8
  nl_abs_tol = 1e-8
  nl_max_its = 10

  l_tol = 1e-3
  l_max_its = 100

  automatic_scaling = true

  petsc_options_iname = '-pc_type'
  petsc_options_value = ' lu'
[]

[Outputs]
  csv = true
[]
