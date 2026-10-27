[outlet]
  type = Outlet1Phase
  input = 'upper:in'
  p = ${p_top}
[]
[upper]
  type = FlowChannel1Phase
  position = '0 0 ${H}'
  n_elems = 10
[]
[junction]
  type = VolumeJunction1Phase
  position = '0 0 ${fparse H / 2}'
  connections = 'upper:out lower:in'
  volume = ${fparse 0.01 + A * jh}
  initial_vel_x = 0
  initial_vel_y = 0
  initial_vel_z = 0
  use_hydrostatic_correction = true
[]
[lower]
  type = FlowChannel1Phase
  position = '0 0 ${fparse H / 2 - jh / 2}'
  n_elems = 4
[]
[wall]
  type = SolidWall1Phase
  input = 'lower:out'
[]
