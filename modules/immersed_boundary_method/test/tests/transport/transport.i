# Manufactured advection, diffusion and reaction on a quadratic spline patch trimmed by a cube.
# u = sin(pi x)^2 sin(pi y)^2 sin(pi z)^2 with velocity (0.6, -0.4, 0.2), diffusivity 0.1 and
# reaction rate 2. The cube wall prescribes the diffusive flux and upwind advective transport.
# Set domain = outside for the region between the cube and the unit box, where the field and
# its gradient vanish on the box faces.
domain = inside
[Mesh]
  [surface]
    type = FileMeshGenerator
    file = cube.stl
    save_with_name = boundary
  []
  [box]
    type = BSplineBoxMeshGenerator
    dim = 3
    degree = 2
    nx = 6
    ny = 6
    nz = 6
  []
  [trim]
    type = FictitiousElementDeletionGenerator
    input = box
    surface = surface
    physical_domain = ${domain}
    cut_test = facet_intersection
    # Cut spans get an unused block ID for the denser rule and the derivative penalty
    cut_block_id = 42
  []
  final_generator = trim
[]
[UserObjects]
  [builder]
    type = BoundaryMeshBuilder
    boundary_mesh = boundary
    check_watertightness = true
  []
  [classifier]
    type = PointInPolyhedronCheckUO
    builder = builder
    point_containment_method = fixed_x_ray
  []
  [wall]
    type = ImmersedSurfaceQuadrature
    builder = builder
    in_out_test = classifier
    physical_domain = ${domain}
    partition_on_grid = true
    order = NINTH
  []
[]
[ImmersedIGA]
  in_out_test = classifier
  physical_domain = ${domain}
  volume_quadrature = moments
[]
[Functions]
  [exact]
    type = ParsedFunction
    expression = 'sin(pi*x)^2*sin(pi*y)^2*sin(pi*z)^2'
  []
  [source]
    type = ParsedFunction
    expression = '(0.6)*pi*sin(2*pi*x)*sin(pi*y)^2*sin(pi*z)^2+(-0.4)*pi*sin(2*pi*y)*sin(pi*x)^2*sin(pi*z)^2+(0.2)*pi*sin(2*pi*z)*sin(pi*x)^2*sin(pi*y)^2-0.1*(2*pi^2*cos(2*pi*x)*sin(pi*y)^2*sin(pi*z)^2+2*pi^2*cos(2*pi*y)*sin(pi*x)^2*sin(pi*z)^2+2*pi^2*cos(2*pi*z)*sin(pi*x)^2*sin(pi*y)^2)+2*sin(pi*x)^2*sin(pi*y)^2*sin(pi*z)^2'
  []
  [flux]
    type = ParsedVectorFunction
    expression_x = '0.1*pi*sin(2*pi*x)*sin(pi*y)^2*sin(pi*z)^2'
    expression_y = '0.1*pi*sin(2*pi*y)*sin(pi*x)^2*sin(pi*z)^2'
    expression_z = '0.1*pi*sin(2*pi*z)*sin(pi*x)^2*sin(pi*y)^2'
  []
[]
[Variables]
  [u]
    family = RATIONAL_BERNSTEIN
    order = SECOND
  []
[]
[Problem]
  material_coverage_check = ONLY_LIST
  material_coverage_block_list = 'bezier 42'
[]
[Materials]
  [transport]
    type = GenericConstantVectorMaterial
    prop_names = velocity
    prop_values = '0.6 -0.4 0.2'
    block = 'bezier 42'
    constant_on = ELEMENT
  []
[]
[FunctorMaterials]
  [flow]
    type = ADGenericVectorFunctorMaterial
    prop_names = flow_velocity
    prop_values = '0.6 -0.4 0.2'
  []
[]
[Kernels]
  [transport]
    type = ConservativeAdvection
    variable = u
    velocity_material = velocity
    block = 'bezier 42'
  []
  [diffusion]
    type = MatDiffusion
    diffusivity = 0.1
    variable = u
    block = 'bezier 42'
  []
  [decay]
    type = Reaction
    rate = 2
    variable = u
    block = 'bezier 42'
  []
  [load]
    type = BodyForce
    variable = u
    function = source
    block = 'bezier 42'
  []
  [controls]
    type = NullKernel
    variable = u
    block = spline_nodes
  []
[]
[DGKernels]
  # A tenth of the diffusivity
  [extension]
    type = ImmersedDerivativeJump
    variable = u
    cut_block_id = 42
    ghost_penalty = 0.01
  []
[]
[DiracKernels]
  [prescribed_flux]
    type = ImmersedFluxBC
    variable = u
    surface_quadrature = wall
    flux_vector = flux
  []
  [transport_flux]
    type = ImmersedAdvectiveFluxBC
    variable = u
    surface_quadrature = wall
    velocity = flow_velocity
    inflow_value = exact
  []
[]
[Executioner]
  type = Steady
  solve_type = NEWTON
  nl_abs_tol = 1e-11
  nl_rel_tol = 1e-11
  petsc_options_iname = '-pc_type -pc_factor_mat_solver_type'
  petsc_options_value = 'lu mumps'
  # The uncut block 0 keeps a fifth order rule; the cut block takes the ninth order rule.
  [Quadrature]
    order = NINTH
    side_order = FIFTH
    custom_blocks = '0'
    custom_orders = 'FIFTH'
  []
[]
[Postprocessors]
  [volume]
    type = VolumePostprocessor
    block = 'bezier 42'
  []
  [wall_area]
    type = ImmersedSurfaceArea
    surface_quadrature = wall
  []
  [weighted_l2]
    type = ElementL2Error
    block = 'bezier 42'
    variable = u
    function = exact
  []
[]
[Outputs]
  exodus = true
  execute_on = FINAL
[]
