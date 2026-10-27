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
  initial_vel = ${fparse m_dot / (rho_initial * A)}
[]
[pump]
  type = Pump1Phase
  connections = 'pipe1:out pipe2:in'
  position = '1 0 0'
  head = ${head}
  volume = ${volume}
  A_ref = ${A}
  scaling_factor_rhoEV = 1e-5
  initial_vel_x = ${fparse m_dot / (rho_initial * A)}
  initial_vel_y = 0
  initial_vel_z = 0
[]
[pipe2]
  type = FlowChannel1Phase
  position = '1 0 0'
  orientation = '1 0 0'
  length = 1
  n_elems = 20
  initial_vel = ${fparse m_dot / (rho_initial * A)}
[]
[outlet]
  type = Outlet1Phase
  input = 'pipe2:out'
  p = 1.318964e+07
[]
