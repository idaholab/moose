# Algebraic operator test, with reaction terms anchoring u=1 and p=2.
# In the u row the coefficient of n_x is 0.9*(2 + 1 - 3).
# In the p row the coefficient of n_x is 0.9*(1-0) - 0.9*1.
[Mesh]
  [curve]
    type = PolyLineMeshGenerator
    points = '0.125 0.125 0  0.875 0.125 0  0.875 0.875 0  0.125 0.875 0'
    loop = true
    save_with_name = surface
  []
  [box]
    type = GeneratedMeshGenerator
    dim = 2
    nx = 2
    ny = 2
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
  [rule]
    type = ImmersedSurfaceQuadrature
    builder = builder
    in_out_test = classifier
    physical_domain = inside
    partition_on_grid = true
  []
  [check]
    type = Terminator
    expression = 'error_u > 1e-9 | error_p > 1e-9'
    error_level = ERROR
    execute_on = TIMESTEP_END
  []
[]
[Variables]
  [u]
  []
  [p]
  []
[]
[Functions]
  [momentum_flux]
    type = ParsedVectorFunction
    expression_x = '3'
    expression_y = '0'
  []
  [mass_flux]
    type = ParsedVectorFunction
    expression_x = '1'
    expression_y = '0'
  []
[]
[FunctorMaterials/velocity]
  type = ADGenericVectorFunctorMaterial
  prop_names = velocity_functor
  prop_values = '1 0 0'
[]
[Kernels]
  [reaction_u]
    type = Reaction
    variable = u
    rate = 100
  []
  [reaction_p]
    type = Reaction
    variable = p
    rate = 100
  []
  [source_u]
    type = BodyForce
    variable = u
    value = 100
  []
  [source_p]
    type = BodyForce
    variable = p
    value = 200
  []
[]
[DiracKernels]
  [pressure]
    type = ImmersedINSPressureTraction
    variable = u
    component = x
    pressure = p
    surface_quadrature = rule
  []
  [advection]
    type = ImmersedAdvectiveFluxBC
    variable = u
    velocity = velocity_functor
    inflow_value = 1
    surface_quadrature = rule
  []
  [balance_u]
    type = ImmersedFluxBC
    variable = u
    flux_vector = momentum_flux
    surface_quadrature = rule
  []
  [mass]
    type = ImmersedINSWall
    variable = p
    row = mass
    component = x
    velocity = u
    wall_value = 0
    surface_quadrature = rule
  []
  [balance_p]
    type = ImmersedFluxBC
    variable = p
    flux_vector = mass_flux
    surface_quadrature = rule
  []
[]
[Postprocessors]
  [error_u]
    type = ElementL2Error
    variable = u
    function = 1
  []
  [error_p]
    type = ElementL2Error
    variable = p
    function = 2
  []
  [average_u]
    type = ElementAverageValue
    variable = u
  []
  [average_p]
    type = ElementAverageValue
    variable = p
  []
  # The wall rule sums to the perimeter of the 0.75 by 0.75 square.
  [perimeter]
    type = ImmersedSurfaceArea
    surface_quadrature = rule
  []
[]
[Preconditioning/smp]
  type = SMP
  full = true
[]
[Executioner]
  type = Steady
  solve_type = NEWTON
  nl_abs_tol = 1e-12
  nl_rel_tol = 1e-12
  [Quadrature]
    order = FIFTH
  []
[]
[Outputs]
  csv = true
  execute_on = TIMESTEP_END
[]
