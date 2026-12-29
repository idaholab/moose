# Solve -Laplacian(u) = 13 u_exact on a fixed nonconvex 200-gon.
# Integrate errors independently on the physical domain in check_flower.py.
nx = 16
bezier_blocks = 'bezier 42'
[Mesh]
  [curve]
    type = ParsedCurveGenerator
    x_formula = '0.5 + (0.3 + 0.08*cos(5*t))*cos(t)'
    y_formula = '0.5 + (0.3 + 0.08*cos(5*t))*sin(t)'
    section_bounding_t_values = '0 ${fparse 2*pi}'
    nums_segments = 200
    is_closed_loop = true
    save_with_name = surface
  []
  [box]
    type = BSplineBoxMeshGenerator
    dim = 2
    degree = 2
    nx = ${nx}
    ny = ${nx}
  []
  [trim]
    type = FictitiousElementDeletionGenerator
    input = box
    surface = curve
    physical_domain = inside
    # Cut spans get an unused block ID so that the derivative penalty acts on their faces only
    cut_block_id = 42
  []
  final_generator = trim
[]
[Functions]
  [exact]
    type = ParsedFunction
    expression = 'cos(2*x)*sin(3*y)'
  []
  [source]
    type = ParsedFunction
    expression = '13*cos(2*x)*sin(3*y)'
  []
[]
[UserObjects]
  [surface_builder]
    type = BoundaryMeshBuilder
    boundary_mesh = surface
    check_watertightness = true
  []
  # The fixed x-ray classifier handles triangles only; a ray casting classifier handles curves
  [in_out]
    type = PointInPolyhedronCheckUO
    builder = surface_builder
  []
  [surface_quadrature]
    type = ImmersedSurfaceQuadrature
    builder = surface_builder
    in_out_test = in_out
    physical_domain = inside
    partition_on_grid = true
    order = EIGHTH
  []
  # Shoelace area and sum of chord lengths of the 200-vertex polygon
  [check_geometry]
    type = Terminator
    expression = 'abs(length - 2.5578682914210185) > 1e-9 | abs(area - 0.2926245246665819) > 1e-9'
    error_level = ERROR
    execute_on = TIMESTEP_END
  []
[]
[ImmersedIGA]
  in_out_test = in_out
  physical_domain = inside
  volume_quadrature = moments
[]
[Variables]
  [u]
    order = SECOND
    family = RATIONAL_BERNSTEIN
  []
[]
[Kernels]
  [diff]
    type = ADDiffusion
    variable = u
    block = '${bezier_blocks}'
  []
  [src]
    type = ADBodyForce
    variable = u
    function = source
    block = '${bezier_blocks}'
  []
  [null]
    type = NullKernel
    variable = u
    block = spline_nodes
  []
[]
[DGKernels]
  [extension]
    type = ImmersedDerivativeJump
    variable = u
    cut_block_id = 42
  []
[]
[DiracKernels]
  [nitsche]
    type = ImmersedNitscheBC
    variable = u
    surface_quadrature = surface_quadrature
    value = exact
  []
[]
[Executioner]
  type = Steady
  solve_type = NEWTON
  petsc_options_iname = '-pc_type -pc_factor_mat_solver_type'
  petsc_options_value = 'lu mumps'
  [Quadrature]
    order = EIGHTH
    side_order = FIFTH
  []
[]
[Postprocessors]
  [length]
    type = ImmersedSurfaceArea
    surface_quadrature = surface_quadrature
  []
  [area]
    type = VolumePostprocessor
    block = '${bezier_blocks}'
  []
[]
[Outputs]
  exodus = true
[]
