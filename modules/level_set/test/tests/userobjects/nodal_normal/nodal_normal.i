# The unit normal of the circles about a point outside the domain, projected from their signed distance and
# compared with the exact normal.
[Mesh]
  type = GeneratedMesh
  dim = 2
  nx = 16
  ny = 16
[]

[Problem]
  solve = false
[]

[Functions]
  [distance]
    type = ParsedFunction
    expression = 'sqrt((x + 0.25)^2 + (y + 0.25)^2) - 0.75'
  []
  [normal_x]
    type = ParsedFunction
    expression = '(x + 0.25) / sqrt((x + 0.25)^2 + (y + 0.25)^2)'
  []
  [normal_y]
    type = ParsedFunction
    expression = '(y + 0.25) / sqrt((x + 0.25)^2 + (y + 0.25)^2)'
  []
[]

[AuxVariables]
  [phi]
    [InitialCondition]
      type = FunctionIC
      function = distance
    []
  []
  [normal]
    family = LAGRANGE_VEC
  []
[]

[UserObjects/normal]
  type = LevelSetNodalNormal
  level_set = phi
  normal = normal
[]

[Postprocessors]
  [error]
    type = ElementVectorL2Error
    variable = normal
    function_x = normal_x
    function_y = normal_y
  []
[]

[Executioner]
  type = Steady
[]

[Outputs]
  csv = true
[]
