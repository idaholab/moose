[inlet]
  type = InletMassFlowRateTemperature1Phase
  input = 'pipe1:in'
  m_dot = ${m_dot}
  T = ${T_in}
[]
[pipe1]
  type = FlowChannel1Phase
  position = '0 0 0'
  orientation = '1 0 0'
  length = 2.5
  n_elems = 40
  A = ${A1}
  initial_vel = ${fparse m_dot / (p_out / (R_specific * T_in) * A1)}
[]
[junction]
  type = JunctionParallelChannels1Phase
  connections = 'pipe1:out pipe2:in'
  position = '2.5 0 0'
  volume = 0.01
  initial_vel_x = ${fparse m_dot / (p_out / (R_specific * T_in) * A1)}
  initial_vel_y = 0
  initial_vel_z = 0
[]
[pipe2]
  type = FlowChannel1Phase
  position = '2.5 0 0'
  orientation = '1 0 0'
  length = 2.5
  n_elems = 40
  A = ${A2}
  initial_vel = ${fparse m_dot / (p_out / (R_specific * T_in) * A2)}
[]
[outlet]
  type = Outlet1Phase
  input = 'pipe2:out'
  p = ${p_out}
[]
