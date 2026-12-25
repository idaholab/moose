# A linear field satisfies -div(K grad u) = 0 for a constant K, and bilinear elements represent
# it exactly. The box and the immersed square prescribe the same linear data. The fitted
# cut cell moments and the grid partitioned wall rule integrate every term exactly, and the
# factor 1 - eps on the wall fluxes makes the consistency flux cancel the weighted bulk flux.
# Each Nitsche variant therefore returns the linear field to roundoff.
exact = '1+2*x-y'
[Mesh]
  [curve]
    type = PolyLineMeshGenerator
    points = '0.2 0.15 0  0.85 0.2 0  0.8 0.85 0  0.15 0.8 0'
    loop = true
    save_with_name = surface
  []
  [box]
    type = GeneratedMeshGenerator
    dim = 2
    nx = 4
    ny = 4
  []
  final_generator = box
[]
[ImmersedIGA]
  in_out_test = classifier
  physical_domain = inside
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
  [rule]
    type = ImmersedSurfaceQuadrature
    builder = builder
    in_out_test = classifier
    physical_domain = inside
    partition_on_grid = true
  []
[]
[Variables]
  [u]
  []
[]
[Functions]
  [exact]
    type = ParsedFunction
    expression = '${exact}'
  []
[]
[Kernels]
  active = diffusion
  [diffusion]
    type = ADDiffusion
    variable = u
  []
  [tensor_diffusion]
    type = AnisotropicDiffusion
    variable = u
    tensor_coeff = '2 0.5 0  0.5 1 0  0 0 1'
  []
[]
[DiracKernels]
  active = wall
  [wall]
    type = ImmersedNitscheBC
    variable = u
    value = exact
    surface_quadrature = rule
  []
  # The symmetric form needs a penalty above the inverse estimate constant of the thinnest cut,
  # about a fifth of a cell here.
  [tensor_wall]
    type = ImmersedNitscheBC
    variable = u
    value = exact
    tensor_coeff = '2 0.5 0  0.5 1 0  0 0 1'
    formulation = symmetric
    penalty = 100
    surface_quadrature = rule
  []
[]
[BCs]
  [box]
    type = FunctionDirichletBC
    variable = u
    boundary = 'left right top bottom'
    function = exact
  []
[]
[Postprocessors]
  [error]
    type = ElementL2Error
    variable = u
    function = exact
  []
  [center]
    type = PointValue
    variable = u
    point = '0.5 0.5 0'
  []
  [sample]
    type = PointValue
    variable = u
    point = '0.4 0.7 0'
  []
  [perimeter]
    type = ImmersedSurfaceArea
    surface_quadrature = rule
  []
  [area]
    type = VolumePostprocessor
  []
[]
[Executioner]
  type = Steady
  solve_type = NEWTON
  nl_abs_tol = 1e-12
  nl_rel_tol = 1e-12
  petsc_options_iname = '-pc_type -pc_factor_mat_solver_type'
  petsc_options_value = 'lu mumps'
  # Three Gauss nodes per direction fit the product of the radius and a bilinear gradient.
  [Quadrature]
    order = FOURTH
  []
[]
[Outputs]
  csv = true
  execute_on = TIMESTEP_END
[]
