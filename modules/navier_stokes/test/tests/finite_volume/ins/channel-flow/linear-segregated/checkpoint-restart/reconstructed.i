# Couples momentum to the pressure through a reconstructed pressure gradient. This gradient is
# relaxed across outer iterations, so it cannot be recomputed from the restored pressure alone.
[FVGradientMethods]
  [reconstructed]
    type = FVReconstructedPressureGradient
    base_gradient_method = green-gauss
  []
[]

[Variables]
  [pressure]
    gradient_method = reconstructed
  []
[]

# Keep the element ids, which order the sampled cell values, independent of the partitioning
[Mesh]
  allow_renumbering = false
[]

# Every cell value at every time step, so a checkpoint recovery mid-transient is compared exactly
[VectorPostprocessors]
  [sample]
    type = ElementValueSampler
    variable = 'vel_x vel_y pressure T'
    sort_by = id
  []
[]

[Outputs]
  exodus = false
  csv = true
  execute_on = 'timestep_end'
[]
