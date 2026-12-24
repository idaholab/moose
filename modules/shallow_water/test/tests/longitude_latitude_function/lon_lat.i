# Evaluates a function of longitude and latitude at points given in Earth-centered Earth-fixed
# coordinates. The wrapped function lon + 1000 * lat encodes both angles in one number.

[Mesh]
  type = GeneratedMesh
  dim = 1
[]

[Problem]
  solve = false
[]

[Functions]
  [lon_lat]
    type = ParsedFunction
    expression = 'x + 1000 * y'
  []
  [f]
    type = SWELongitudeLatitudeFunction
    function = lon_lat
  []
[]

[Postprocessors]
  # 90 degrees west on the equator: -90
  [west]
    type = FunctionValuePostprocessor
    function = f
    point = '0 -2 0'
  []
  # 45 degrees east on the equator: 45
  [east]
    type = FunctionValuePostprocessor
    function = f
    point = '3 3 0'
  []
  # antimeridian at 45 degrees north: 180 + 45000
  [north]
    type = FunctionValuePostprocessor
    function = f
    point = '-1 0 1'
  []
  # Greenwich meridian at 30 degrees south: -30000
  [south]
    type = FunctionValuePostprocessor
    function = f
    point = '${fparse sqrt(3)} 0 -1'
  []
[]

[Executioner]
  type = Steady
[]

[Outputs]
  csv = true
[]
