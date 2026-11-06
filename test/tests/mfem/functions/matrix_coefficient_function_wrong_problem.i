[Mesh]
  type = GeneratedMesh
  dim = 1
[]

[Problem]
  type = FEProblem
[]

[Functions]
  [sigma]
    type = MFEMMatrixCoefficientFunction
    matrix = '1'
  []
[]

[Executioner]
  type = Steady
[]
