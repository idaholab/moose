# Transient startup of the DFG 2D-1 flow on the coarse linear spline background of cylinder.i:
# four BDF2 steps from rest. Exercises the time derivative with the immersed volume weights and the
# transient wall penalty of ImmersedINSWall (row = momentum, temporal_penalty).
# Channel [0, 2.2] x [0, 0.41]; cylinder centre (0.2, 0.2), radius 0.05; rho = 1, mu = 1e-3.

# The immersed cylinder: a closed polygon of 512 straight segments (EDGE2) through points on the
# circle, so the points a1 = (0.15, 0.2) and a2 = (0.25, 0.2) used for the pressure difference are
# vertices of the polygon.
[Mesh/cylinder]
  type = ParsedCurveGenerator
  x_formula = '0.2 + 0.05*cos(t)'
  y_formula = '0.2 + 0.05*sin(t)'
  section_bounding_t_values = '0 ${fparse 2*pi}'
  nums_segments = 512
  is_closed_loop = true
  save_with_name = surface
[]
# The background: a uniform open B-spline patch covering the whole channel.
[Mesh/box]
  type = BSplineBoxMeshGenerator
  dim = 2
  degree = 1
  nx = 54
  ny = 10
  xmin = 0
  xmax = 2.2
  ymin = 0
  ymax = 0.41
[]
# Remove the elements that lie entirely inside the cylinder; elements cut by it go to block 42.
[Mesh/trim]
  type = FictitiousElementDeletionGenerator
  input = box
  surface = cylinder
  physical_domain = outside
  cut_block_id = 42
[]
# Boundary conditions act on the spline control points (block spline_nodes). An open B-spline
# interpolates its end control points, so the control points on x = 0 and y = 0, H carry the
# boundary values exactly.
[Mesh/inlet]
  type = ParsedGenerateNodeset
  input = trim
  included_subdomains = spline_nodes
  expression = 'x < 1e-9'
  new_nodeset_name = inlet
[]
[Mesh/walls]
  type = ParsedGenerateNodeset
  input = inlet
  included_subdomains = spline_nodes
  expression = 'y < 1e-9 | y > 0.41 - 1e-9'
  new_nodeset_name = walls
[]
[Mesh]
  final_generator = walls
[]

[UserObjects/surface_builder]
  type = BoundaryMeshBuilder
  boundary_mesh = surface
  check_watertightness = true
[]
[UserObjects/inside]
  type = PointInPolyhedronCheckUO
  builder = surface_builder
[]
# Quadrature on the cylinder wall, split at the background cell faces.
[UserObjects/wall]
  type = ImmersedSurfaceQuadrature
  builder = surface_builder
  in_out_test = inside
  physical_domain = outside
  partition_on_grid = true
  order = SIXTH
[]
# Finite cell weighting: exact polygon moments on cut cells, weight outside_factor inside the cylinder.
[ImmersedIGA]
  in_out_test = inside
  physical_domain = outside
  volume_quadrature = moments
  outside_factor = 1e-10
[]
[Problem]
  material_coverage_check = ONLY_LIST
  material_coverage_block_list = 'bezier 42'
[]
[Materials/props]
  type = GenericConstantMaterial
  prop_names = 'rho mu'
  prop_values = '1 0.001'
  block = 'bezier 42'
  constant_on = ELEMENT
[]
[GlobalParams]
  u = ux
  v = uy
  pressure = p
  integrate_p_by_parts = true
  convective_term = true
[]
# Equal order velocity and pressure; PSPG makes the pair stable, SUPG controls convection.
[Variables/p]
  family = RATIONAL_BERNSTEIN
  order = FIRST
[]
[Variables/ux]
  family = RATIONAL_BERNSTEIN
  order = FIRST
[]
[Variables/uy]
  family = RATIONAL_BERNSTEIN
  order = FIRST
[]
[Kernels/mass]
  type = INSMass
  block = 'bezier 42'
  variable = p
  pspg = true
[]
[Kernels/mom_ux]
  type = INSMomentumLaplaceForm
  variable = ux
  component = 0
  supg = true
  block = 'bezier 42'
[]
[Kernels/mom_uy]
  type = INSMomentumLaplaceForm
  variable = uy
  component = 1
  supg = true
  block = 'bezier 42'
[]
# The control point block has no equations of its own.
[Kernels/time_ux]
  type = INSMomentumTimeDerivative
  variable = ux
  block = 'bezier 42'
[]
[Kernels/time_uy]
  type = INSMomentumTimeDerivative
  variable = uy
  block = 'bezier 42'
[]
[Kernels/p_nodes]
  type = NullKernel
  variable = p
  block = spline_nodes
[]
[Kernels/ux_nodes]
  type = NullKernel
  variable = ux
  block = spline_nodes
[]
[Kernels/uy_nodes]
  type = NullKernel
  variable = uy
  block = spline_nodes
[]
# Every term of the immersed wall, built from one set of values.
[ImmersedFlowWall/cylinder]
  velocity = 'ux uy'
  pressure = p
  surface_quadrature = wall
  viscosity = 1e-3
  formulation = symmetric
  ghost_penalty = 0.01
  # With a small time step the inertia rho h / dt dominates the viscous Nitsche penalty
  # mu / h; this term keeps the no slip condition enforced.
  temporal_penalty = 1
  cut_block_id = 42
  block = 'bezier 42'
[]
[Functions/inflow]
  type = ParsedFunction
  # Parabolic profile. For degree 2 the control point value of a quadratic is its value at the
  # Greville point plus a h^2 / 4 on interior control points (blossoming), so the spline
  # reproduces the parabola exactly.
  expression = '7.138607971445569*y*(0.41-y)'
[]
[BCs/inlet_ux]
  type = FunctionDirichletBC
  variable = ux
  boundary = inlet
  function = inflow
[]
[BCs/inlet_uy]
  type = DirichletBC
  variable = uy
  boundary = inlet
  value = 0
[]
[BCs/walls_ux]
  type = DirichletBC
  variable = ux
  boundary = walls
  value = 0
[]
[BCs/walls_uy]
  type = DirichletBC
  variable = uy
  boundary = walls
  value = 0
[]
[Postprocessors/p_front]
  type = PointValue
  variable = p
  point = '0.15 0.2 0'
[]
[Postprocessors/p_back]
  type = PointValue
  variable = p
  point = '0.25 0.2 0'
[]
[Postprocessors/dp]
  type = ParsedPostprocessor
  expression = 'p_front - p_back'
  pp_names = 'p_front p_back'
[]
[Postprocessors/flux_x]
  type = ElementIntegralVariablePostprocessor
  variable = ux
  block = 'bezier 42'
[]
[Postprocessors/fluid_area]
  type = VolumePostprocessor
  block = 'bezier 42'
[]
[Postprocessors/wall_length]
  type = ImmersedSurfaceArea
  surface_quadrature = wall
[]
[Preconditioning/full]
  type = SMP
  full = true
[]
[Executioner]
  type = Transient
  scheme = bdf2
  dt = 0.05
  num_steps = 4
  solve_type = NEWTON
  nl_rel_tol = 1e-10
  nl_abs_tol = 1e-12
  nl_max_its = 20
  petsc_options_iname = '-pc_type -pc_factor_mat_solver_type'
  petsc_options_value = 'lu mumps'
  [Quadrature]
    order = FIFTH
    side_order = THIRD
  []
[]
[Outputs]
  csv = true
[]
