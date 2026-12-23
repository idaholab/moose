[outlet]
  type = Outlet1Phase
  input = 'upper:in'
  p = ${p_top}
[]
[upper]
  type = FlowChannel1Phase
  position = '0 0 ${H}'
  orientation = '0 0 -1'
  length = ${fparse H / 2}
  n_elems = 10
  A = 0.5
[]
[junction]
  type = VolumeJunction1Phase
  position = '0 0 ${fparse H / 2}'
  connections = 'upper:out lower:in branch:in'
  volume = 0.01
  initial_vel_x = 0
  initial_vel_y = 0
  initial_vel_z = 0
  use_hydrostatic_correction = true
[]
[lower]
  type = FlowChannel1Phase
  position = '0 0 ${fparse H / 2}'
  orientation = '0 0 -1'
  length = ${fparse H / 2}
  n_elems = 4
  A = 0.5
[]
[wall]
  type = SolidWall1Phase
  input = 'lower:out'
[]
[branch]
  type = FlowChannel1Phase
  position = '0 0 ${fparse H / 2}'
  orientation = '1 0 0'
  length = 2
  n_elems = 4
  A = 0.2
[]
[branch_wall]
  type = SolidWall1Phase
  input = 'branch:out'
[]
