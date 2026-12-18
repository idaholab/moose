# Patch test and geometry verification on a genus one surface. A ray in the plane of a torus
# that passes through its hole crosses the surface four times, so the point containment parity and the facet
# columns of the moment rule are exercised in a way a convex body never reaches.
#
# Torus with its axis along z, major radius 1 and minor radius 0.3, inside the box
# [-1.5, 1.5] x [-1.5, 1.5] x [-0.5, 0.5] of 15 x 15 x 5 trilinear cells (h = 0.2). The physical
# domain is the inside of the tube.
#
# The exact solution 1 + 2x - 3y + z/2 is harmonic and lies in the trilinear space, so a consistent
# method reproduces it to roundoff on every cut: the only boundary condition is the immersed
# Nitsche condition on the torus, and l2_error must stay near machine precision. The ghost penalty
# is active and must not disturb that, since a linear field has no derivative jumps.
#
# The rules integrate the faceted surface exactly, so the references are the measures of the
# triangulation and not those of the smooth torus. For the 32 x 16 surface of torus.stl, written by
# make_torus_stl.py, the volume is 1.7201164965 and the area 11.7204074185; the smooth torus has
# 2 pi^2 R r^2 = 1.7765287922 and 4 pi^2 R r = 11.8435252813.
[Mesh/surface]
  type = FileMeshGenerator
  file = torus.stl
  save_with_name = body
[]
[Mesh/box]
  type = GeneratedMeshGenerator
  dim = 3
  nx = 15
  ny = 15
  nz = 5
  xmin = -1.5
  xmax = 1.5
  ymin = -1.5
  ymax = 1.5
  zmin = -0.5
  zmax = 0.5
[]
[Mesh/trim]
  type = FictitiousElementDeletionGenerator
  input = box
  surface = surface
  physical_domain = inside
  cut_test = facet_intersection
  cut_block_id = 42
[]
[Mesh]
  final_generator = trim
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
  physical_domain = inside
  partition_on_grid = true
  order = FOURTH
[]
[ImmersedIGA]
  in_out_test = inside
  physical_domain = inside
  volume_quadrature = moments
  outside_factor = 1e-10
[]
[Functions/exact]
  type = ParsedFunction
  expression = '1 + 2*x - 3*y + 0.5*z'
[]
[Variables/u]
[]
[Kernels/diff]
  type = ADDiffusion
  variable = u
  block = '0 42'
[]
# The only boundary condition: the immersed surface carries the exact values weakly.
[DiracKernels/nitsche]
  type = ImmersedNitscheBC
  variable = u
  value = exact
  surface_quadrature = wall
[]
# Ghost penalty on the faces of cut cells. A linear field has no derivative jump, so it is
# inactive here and the patch test also shows that it adds no inconsistency.
[DGKernels/ghost]
  type = ImmersedDerivativeJump
  variable = u
  block = '0 42'
  cut_block_id = 42
  ghost_penalty = 0.01
[]
[Executioner]
  type = Steady
  solve_type = NEWTON
  petsc_options_iname = '-pc_type -pc_factor_mat_solver_type'
  petsc_options_value = 'lu mumps'
  [Quadrature]
    order = FIFTH
  []
[]
[Postprocessors/volume]
  type = VolumePostprocessor
  block = '0 42'
[]
[Postprocessors/area]
  type = ImmersedSurfaceArea
  surface_quadrature = wall
[]
[Postprocessors/l2_error]
  type = ElementL2Error
  variable = u
  function = exact
  block = '0 42'
[]
[Outputs]
  csv = true
[]
