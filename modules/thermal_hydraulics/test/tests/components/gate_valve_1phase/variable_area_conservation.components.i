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
[valve]
  type = GateValve1Phase
  connections = 'pipe1:out pipe2:in'
  open_area_fraction = 1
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
