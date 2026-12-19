# A half filled 0.5 by 1 cell has weighted area 0.25 + 0.1*0.25.
# The shared unit edge has weighted length 0.5 + 0.1*0.5.
[Mesh]
  [curve]
    type = PolyLineMeshGenerator
    points = '-0.1 -0.1 0  1.1 -0.1 0  1.1 0.5 0  -0.1 0.5 0'
    loop = true
    save_with_name = surface
  []
  [box]
    type = GeneratedMeshGenerator
    dim = 2
    nx = 2
    ny = 1
  []
  final_generator = box
[]
[ImmersedIGA]
  in_out_test = classifier
  physical_domain = inside
  outside_factor = 0.1
  volume_quadrature = moments
[]
[UserObjects]
  [builder]
    type = BoundaryMeshBuilder
    boundary_mesh = surface
    check_watertightness = true
  []
  [classifier]
    type = PointInPolyhedronCheckUO
    builder = builder
  []
  [check]
    type = Terminator
    expression = 'abs(volume-0.55) > 1e-12 | error_u > 1e-9'
    error_level = ERROR
    execute_on = TIMESTEP_END
  []
[]
[Variables/u]
  family = MONOMIAL
  order = CONSTANT
[]
[Kernels/reaction]
  type = ImmersedMeasureReaction
  variable = u
[]
[DGKernels/source]
  type = ImmersedMeasureSource
  variable = u
[]
[Postprocessors]
  [volume]
    type = VolumePostprocessor
  []
  [error_u]
    type = ElementL2Error
    variable = u
    function = 1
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
