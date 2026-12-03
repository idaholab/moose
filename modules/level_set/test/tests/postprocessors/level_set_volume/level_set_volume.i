# The area, or volume in 3D, on each side of the zero contour of a nodal signed distance to a circle (sphere)
# of radius 0.25
[Mesh]
  [gen]
    type = GeneratedMeshGenerator
    dim = 2
    nx = 16
    ny = 16
  []
[]

[Problem]
  solve = false
[]

[AuxVariables/u]
  [InitialCondition]
    type = FunctionIC
    function = shape
  []
[]

# A disk, or a sphere in 3D, of radius 0.25; u > 0 inside
[Functions/shape]
  type = ParsedFunction
  expression = 'r - sqrt((x - cx)^2 + (y - 0.5)^2 + (z - cz)^2)'
  symbol_names = 'r cx cz'
  symbol_values = '0.25 0.5 0'
[]

[Postprocessors]
  [inside]
    type = LevelSetVolume
    variable = u
    location = inside
  []
  [outside]
    type = LevelSetVolume
    variable = u
    location = outside
  []
  [subdivided]
    type = LevelSetVolume
    variable = u
    location = outside
    subdivisions = 4
  []
[]

[Executioner]
  type = Steady
[]

[Outputs]
  csv = true
  execute_on = 'TIMESTEP_END'
[]
