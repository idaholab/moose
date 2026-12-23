[Mesh]
  [node]
    type = ElementGenerator
    nodal_positions = '0 0 0'
    element_connectivity = '0'
    elem_type = NODEELEM
  []
[]

[Variables]
  [u]
  []
[]

[AuxVariables]
  [v]
    family = LAGRANGE_VEC
  []
[]

[NodalKernels]
  [time]
    type = TimeDerivativeNodalKernel
    variable = u
  []
  [rate]
    type = ConstantRate
    variable = u
    rate = 1
  []
[]

[Postprocessors]
  [u]
    type = AverageNodalVariableValue
    variable = u
  []
[]

[Problem]
  kernel_coverage_check = false
[]

[Executioner]
  type = Transient
  num_steps = 5
  dt = 0.1
[]

[Outputs]
  csv = true
[]
