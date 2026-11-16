# Halves the u it receives from cranic_transfer.i, for that app to copy back.

[Mesh]
  type = GeneratedMesh
  dim = 1
[]

[Problem]
  solve = false
[]

[AuxVariables]
  [u]
  []
  [half]
  []
[]

[AuxKernels]
  [half]
    type = ParsedAux
    variable = half
    coupled_variables = u
    expression = 'u / 2'
    execute_on = TIMESTEP_END
  []
[]

[Executioner]
  type = Transient
[]
