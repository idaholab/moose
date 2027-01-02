# The quadrature points on the displaced mesh carry derivatives with respect to the displacements,
# so the AD Jacobian of this boundary condition exercises the chain rule through every transform,
# the inner function, and the outer expression of the TransformedFunction.

[Mesh]
  [cube]
    type = GeneratedMeshGenerator
    dim = 3
    xmin = 0.6
    xmax = 0.8
    ymin = 1.2
    ymax = 1.4
    zmin = -0.5
    zmax = -0.3
  []
[]

[GlobalParams]
  displacements = 'disp_x disp_y disp_z'
[]

[Functions]
  [f]
    type = ParsedFunction
    expression = 'sin(x) * y^2 + z * t + x * t^2'
  []
  [g]
    type = TransformedFunction
    function = f
    x_transform = 'x * y'
    y_transform = 'y + t'
    z_transform = 'z^2'
    t_transform = '2 * t'
    expression = 'f^2 + c * x * t'
    constant_names = 'c'
    constant_expressions = '3'
  []
[]

[Variables]
  [u]
  []
  [disp_x]
    [InitialCondition]
      type = FunctionIC
      function = '0.1 * y * z'
    []
  []
  [disp_y]
    [InitialCondition]
      type = FunctionIC
      function = '0.1 * x * z'
    []
  []
  [disp_z]
    [InitialCondition]
      type = FunctionIC
      function = '0.1 * x * y'
    []
  []
[]

[Kernels]
  [diff_u]
    type = ADDiffusion
    variable = u
  []
  [diff_x]
    type = ADDiffusion
    variable = disp_x
  []
  [diff_y]
    type = ADDiffusion
    variable = disp_y
  []
  [diff_z]
    type = ADDiffusion
    variable = disp_z
  []
[]

[BCs]
  [neumann]
    type = ADFunctionNeumannBC
    variable = u
    boundary = 'right top front'
    function = g
    use_displaced_mesh = true
  []
[]

[Preconditioning]
  [smp]
    type = SMP
    full = true
  []
[]

# Nonzero time so that the time-dependent terms of g and their derivatives do not vanish
[Executioner]
  type = Transient
  solve_type = NEWTON
  start_time = 0.8
  dt = 0.1
  num_steps = 1
[]
