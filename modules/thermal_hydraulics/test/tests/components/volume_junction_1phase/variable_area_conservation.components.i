[inlet]
  type = InletMassFlowRateTemperature1Phase
  input = 'pipe1:in'
  m_dot = ${m_dot}
  T = 393.15
[]
[pipe1]
  type = FlowChannel1Phase
  position = '0 0 0'
  orientation = '1 0 0'
  length = 1
  n_elems = 20
  A = A1_fn
[]
[junction]
  type = VolumeJunction1Phase
  connections = 'pipe1:out pipe2:in'
  position = '1 0 0'
  volume = 0.1
  scaling_factor_rhoEV = 1e-5
  initial_vel_x = 0.5
  initial_vel_y = 0
  initial_vel_z = 0
[]
[pipe2]
  type = FlowChannel1Phase
  position = '1 0 0'
  orientation = '1 0 0'
  length = 1
  n_elems = 20
  A = A2_fn
[]
[outlet]
  type = Outlet1Phase
  input = 'pipe2:out'
  p = 1.318964e+07
[]
