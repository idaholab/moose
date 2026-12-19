# Steady incompressible flow past a stationary no slip sphere of unit radius on a trimmed
# linear spline background. The inlet speed is 1, the density 1 and the viscosity 2, so the
# diameter Reynolds number is 1. The far faces other than the outlet prescribe the inlet
# velocity; the box is five radii wide, so the flow is confined.
[Mesh/surface]
  type = FileMeshGenerator
  file = sphere.stl
  save_with_name = body
[]
[Mesh/box]
  type = BSplineBoxMeshGenerator
  dim = 3
  degree = 1
  nx = 9
  ny = 6
  nz = 6
  xmin = -2.5
  xmax = 5.0
  ymin = -2.5
  ymax = 2.5
  zmin = -2.5
  zmax = 2.5
[]
[Mesh/trim]
  type = FictitiousElementDeletionGenerator
  input = box
  surface = surface
  physical_domain = outside
  cut_test = facet_intersection
  cut_block_id = 42
[]
[Mesh/far]
  type = ParsedGenerateNodeset
  input = trim
  included_subdomains = spline_nodes
  expression = '(x < -2.49999999) | (abs(y) > 2.49999999) | (abs(z) > 2.49999999)'
  new_nodeset_name = prescribed
[]
[Mesh]
  final_generator = far
[]

[UserObjects/body_geom]
  type = BoundaryMeshBuilder
  boundary_mesh = body
  check_watertightness = true
[]
[UserObjects/inside]
  type = PointInPolyhedronCheckUO
  builder = body_geom
  point_containment_method = fixed_x_ray
[]
[UserObjects/wall]
  type = ImmersedSurfaceQuadrature
  builder = body_geom
  in_out_test = inside
  physical_domain = outside
  partition_on_grid = true
  order = FOURTH
[]
[ImmersedIGA]
  in_out_test = inside
  physical_domain = outside
  volume_quadrature = moments
  outside_factor = 1e-8
[]
[Problem]
  material_coverage_check = ONLY_LIST
  material_coverage_block_list = 'bezier 42'
[]
[Materials/props]
  type = GenericConstantMaterial
  prop_names = 'rho mu'
  prop_values = '1 2'
  block = 'bezier 42'
  constant_on = ELEMENT
[]
[GlobalParams]
  u = ux
  v = uy
  w = uz
  pressure = p
  integrate_p_by_parts = true
  convective_term = true
[]
[Variables/p]
  family = RATIONAL_BERNSTEIN
  order = FIRST
[]
[Kernels/mass]
  type = INSMass
  block = 'bezier 42'
  variable = p
  pspg = true
[]
[Kernels/p_nodes]
  type = NullKernel
  block = spline_nodes
  variable = p
[]
[Variables/ux]
  family = RATIONAL_BERNSTEIN
  order = FIRST
[]
[Kernels/ux_nodes]
  type = NullKernel
  variable = ux
  block = spline_nodes
[]
[Kernels/mom_ux]
  type = INSMomentumLaplaceForm
  variable = ux
  component = 0
  block = 'bezier 42'
[]
[DiracKernels/no_slip_ux]
  type = ImmersedNitscheBC
  formulation = symmetric
  variable = ux
  coefficient = 2
  value = 0
  surface_quadrature = wall
  penalty = 160
[]
[DiracKernels/normal_ux]
  type = ImmersedINSWall
  formulation = symmetric
  surface_quadrature = wall
  variable = p
  row = mass
  component = x
  velocity = ux
[]
[DiracKernels/pressure_ux]
  type = ImmersedINSPressureTraction
  variable = ux
  component = x
  surface_quadrature = wall
[]
[BCs/far_ux]
  type = DirichletBC
  variable = ux
  boundary = prescribed
  value = 1
[]
[Variables/uy]
  family = RATIONAL_BERNSTEIN
  order = FIRST
[]
[Kernels/uy_nodes]
  type = NullKernel
  variable = uy
  block = spline_nodes
[]
[Kernels/mom_uy]
  type = INSMomentumLaplaceForm
  variable = uy
  component = 1
  block = 'bezier 42'
[]
[DiracKernels/no_slip_uy]
  type = ImmersedNitscheBC
  formulation = symmetric
  variable = uy
  coefficient = 2
  value = 0
  surface_quadrature = wall
  penalty = 160
[]
[DiracKernels/normal_uy]
  type = ImmersedINSWall
  formulation = symmetric
  surface_quadrature = wall
  variable = p
  row = mass
  component = y
  velocity = uy
[]
[DiracKernels/pressure_uy]
  type = ImmersedINSPressureTraction
  variable = uy
  component = y
  surface_quadrature = wall
[]
[BCs/far_uy]
  type = DirichletBC
  variable = uy
  boundary = prescribed
  value = 0
[]
[Variables/uz]
  family = RATIONAL_BERNSTEIN
  order = FIRST
[]
[Kernels/uz_nodes]
  type = NullKernel
  variable = uz
  block = spline_nodes
[]
[Kernels/mom_uz]
  type = INSMomentumLaplaceForm
  variable = uz
  component = 2
  block = 'bezier 42'
[]
[DiracKernels/no_slip_uz]
  type = ImmersedNitscheBC
  formulation = symmetric
  variable = uz
  coefficient = 2
  value = 0
  surface_quadrature = wall
  penalty = 160
[]
[DiracKernels/normal_uz]
  type = ImmersedINSWall
  formulation = symmetric
  surface_quadrature = wall
  variable = p
  row = mass
  component = z
  velocity = uz
[]
[DiracKernels/pressure_uz]
  type = ImmersedINSPressureTraction
  variable = uz
  component = z
  surface_quadrature = wall
[]
[BCs/far_uz]
  type = DirichletBC
  variable = uz
  boundary = prescribed
  value = 0
[]
[Postprocessors/fluid_volume]
  type = VolumePostprocessor
  block = 'bezier 42'
[]
[Postprocessors/wall_area]
  type = ImmersedSurfaceArea
  surface_quadrature = wall
[]
[Preconditioning/full]
  type = SMP
  full = true
[]
[Executioner]
  type = Steady
  solve_type = NEWTON
  nl_rel_tol = 1e-9
  nl_abs_tol = 1e-10
  nl_max_its = 14
  petsc_options_iname = '-pc_type -pc_factor_mat_solver_type'
  petsc_options_value = 'lu mumps'
  [Quadrature]
    order = FIFTH
    side_order = THIRD
    custom_blocks = '0'
    custom_orders = THIRD
  []
[]
# Ghost penalty on the faces of the cut cells, scaled by the viscosity mu = 2.
[DGKernels]
  [extend_x]
    type = ImmersedDerivativeJump
    variable = ux
    block = 'bezier 42'
    cut_block_id = 42
    ghost_penalty = 0.01
    coefficient = 2
  []
  [extend_y]
    type = ImmersedDerivativeJump
    variable = uy
    block = 'bezier 42'
    cut_block_id = 42
    ghost_penalty = 0.01
    coefficient = 2
  []
  [extend_z]
    type = ImmersedDerivativeJump
    variable = uz
    block = 'bezier 42'
    cut_block_id = 42
    ghost_penalty = 0.01
    coefficient = 2
  []
[]
[Outputs]
  exodus = true
  file_base = sphere_flow
[]
