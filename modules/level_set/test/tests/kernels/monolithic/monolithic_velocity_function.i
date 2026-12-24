# Overlay on monolithic.i that gives the advection kernel a velocity function evaluated at the quadrature
# points; it varies in space, so it differs from its interpolant on the mesh
[Functions]
  [vx]
    type = ParsedFunction
    expression = '1 + 0.5 * sin(2 * pi * y)'
  []
  [vy]
    type = ParsedFunction
    expression = '1'
  []
[]

[FunctorMaterials/velocity_exact]
  type = ADGenericVectorFunctorMaterial
  prop_names = velocity_exact
  prop_values = 'vx vy 0'
[]

[Kernels/advection]
  velocity = velocity_exact
[]

[Outputs]
  file_base = velocity_function
[]
