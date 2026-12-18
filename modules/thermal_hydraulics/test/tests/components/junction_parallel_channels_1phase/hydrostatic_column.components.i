[outlet]
  type = Outlet1Phase
  input = 'upper:in'
  p = ${p_top}
[]
[upper]
  type = FlowChannel1Phase
  position = '0 0 ${H}'
  n_elems = 10
  A = 0.5
[]
[junction]
  type = JunctionParallelChannels1Phase
  position = '0 0 ${fparse H / 2}'
  connections = 'upper:out lower:in'
  volume = 0.01
  initial_vel_x = 0
  initial_vel_y = 0
  initial_vel_z = 0
  use_hydrostatic_correction = true
[]
[lower]
  type = FlowChannel1Phase
  position = '0 0 ${fparse H / 2}'
  n_elems = 4
  A = 0.25
[]
[wall]
  type = SolidWall1Phase
  input = 'lower:out'
[]
