# With r=(x-a)/s, the physical tetrahedron is the standard 3-simplex in r.
# Its integral of r_x^2 r_y r_z is s^3 * (2!1!1!)/7! = s^3/2520.
ax = 0.3125
ay = 0.40625
az = 0.359375
s = 0.0625
body_volume = '${fparse s^3/6}'
body_moment = '${fparse s^3/2520}'
box_moment = '${fparse (((1-ax)^3+ax^3)/3)*(0.5-ay)*(0.5-az)/s^4}'
surface_file = tetrahedron.stl
integrand = '(x-${ax})^2*(y-${ay})*(z-${az})/${s}^4'

eps = 1e-7
domain = inside
expected_volume = '${fparse eps+(1-eps)*body_volume}'
expected_moment = '${fparse eps*box_moment+(1-eps)*body_moment}'

[Mesh]
  [surface]
    type = FileMeshGenerator
    file = ${surface_file}
    save_with_name = 'surface'
  []
  [box]
    type = GeneratedMeshGenerator
    dim = 3
  []
  final_generator = box
[]
[UserObjects]
  [builder]
    type = BoundaryMeshBuilder
    boundary_mesh = surface
  []
  [classifier]
    type = PointInPolyhedronCheckUO
    builder = builder
    point_containment_method = fixed_x_ray
  []
  [check]
    type = Terminator
    expression = 'abs(volume-(${expected_volume})) > 1e-12 |
                  abs(moment-(${expected_moment})) > 2e-11'
    execute_on = TIMESTEP_END
    error_level = ERROR
  []
[]
[ImmersedIGA]
  in_out_test = classifier
  physical_domain = ${domain}
  outside_factor = ${eps}
  volume_quadrature = moments
[]
[Functions]
  [product]
    type = ParsedFunction
    expression = '${integrand}'
  []
[]
[Postprocessors]
  [volume]
    type = VolumePostprocessor
  []
  [moment]
    type = FunctionElementIntegral
    function = product
  []
[]
[Problem]
  solve = false
[]
[Executioner]
  type = Steady
  [Quadrature]
    order = FOURTH
  []
[]
[Outputs]
  csv = true
  execute_on = TIMESTEP_END
[]
