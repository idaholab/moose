# Mesh adaptivity for vortex_reinit.i: level_set-opt -i vortex_reinit.i vortex_reinit_adaptive.i
# The interface is refined levels times, to h = 1 / (n 2^levels), and epsilon spans 0.75 of those elements.
levels = 3
epsilon = ${fparse 0.75 / (n * 2^levels)}

[Adaptivity]
  # Refine where 0.01 < phi < 0.99, about 3.5 elements either side of the interface; coarsen where phi is within
  # 0.001 of 0 or 1; leave the buffer between them unchanged
  marker = band
  initial_marker = band
  initial_steps = ${levels}
  max_h_level = ${levels}
  [Markers/band]
    type = ValueRangeMarker
    variable = phi
    lower_bound = 0.01
    upper_bound = 0.99
    buffer_size = 0.009
    third_state = DO_NOTHING
  []
[]

[Transfers/marker_to_sub]
  # Refine the reinitialization mesh with the parent's, so the copy transfers see identical meshes.
  type = LevelSetMeshRefinementTransfer
  to_multi_app = reinit
  source_variable = band
  variable = marker
[]
