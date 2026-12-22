# Two unit-height cells of width 0.5 share the face at x = 0.5.
# The standard points right of the face have half weight, so the cells measure 0.5 and 0.25.
# The reaction and the face source give each cell the ratio of its neighbor's measure to its own.
# With interface = 0.25 the shared face also has half weight, which the face check sees.
[Mesh]
  [gen]
    type = GeneratedMeshGenerator
    dim = 2
    nx = 2
    ny = 1
  []
[]
[TestElementQuadrature]
[]
[Variables]
  [u]
    family = MONOMIAL
    order = CONSTANT
  []
[]
[Kernels]
  [reaction]
    type = ADJxWConsistencyReaction
    variable = u
  []
[]
[DGKernels]
  [source]
    type = ADNeighborVolumeSource
    variable = u
  []
[]
[Functions]
  [x_coord]
    type = ParsedFunction
    expression = 'x'
  []
[]
[Postprocessors]
  [volume]
    type = VolumePostprocessor
  []
  [moment]
    type = FunctionElementIntegral
    function = x_coord
  []
  [u_min]
    type = ElementExtremeValue
    variable = u
    value_type = min
  []
  [u_max]
    type = ElementExtremeValue
    variable = u
    value_type = max
  []
[]
[Executioner]
  type = Steady
  solve_type = NEWTON
  nl_abs_tol = 1e-12
  [Quadrature]
    order = THIRD
    side_order = THIRD
  []
[]
[Outputs]
  csv = true
  execute_on = TIMESTEP_END
[]
