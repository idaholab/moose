# Compares the value, gradient, and time derivative of a TransformedFunction that transforms every
# coordinate and time against the composed function written out as one ParsedFunction, whose
# derivatives libMesh computes symbolically. The largest relative difference between the 'g_*' and
# 'exact_*' values must vanish to round-off.

[Mesh]
  type = GeneratedMesh
  dim = 3
  xmin = 0.6
  xmax = 0.8
  ymin = 1.2
  ymax = 1.4
  zmin = -0.5
  zmax = -0.3
[]

[Problem]
  solve = false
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
  [exact]
    type = ParsedFunction
    expression = '(sin(x * y) * (y + t)^2 + z^2 * 2 * t + x * y * (2 * t)^2)^2 + 3 * x * t'
  []
[]

[AuxVariables]
  [g_value]
    family = MONOMIAL
    order = CONSTANT
  []
  [exact_value]
    family = MONOMIAL
    order = CONSTANT
  []
  [g_dot]
    family = MONOMIAL
    order = CONSTANT
  []
  [exact_dot]
    family = MONOMIAL
    order = CONSTANT
  []
  [g_grad]
    family = MONOMIAL_VEC
    order = CONSTANT
  []
  [exact_grad]
    family = MONOMIAL_VEC
    order = CONSTANT
  []
  [g_grad_x]
    family = MONOMIAL
    order = CONSTANT
  []
  [g_grad_y]
    family = MONOMIAL
    order = CONSTANT
  []
  [g_grad_z]
    family = MONOMIAL
    order = CONSTANT
  []
  [exact_grad_x]
    family = MONOMIAL
    order = CONSTANT
  []
  [exact_grad_y]
    family = MONOMIAL
    order = CONSTANT
  []
  [exact_grad_z]
    family = MONOMIAL
    order = CONSTANT
  []
  [diff]
    family = MONOMIAL
    order = CONSTANT
  []
[]

[AuxKernels]
  [g_value]
    type = FunctorAux
    variable = g_value
    functor = g
  []
  [exact_value]
    type = FunctorAux
    variable = exact_value
    functor = exact
  []
  [g_dot]
    type = TimeDerivativeAux
    variable = g_dot
    functor = g
  []
  [exact_dot]
    type = TimeDerivativeAux
    variable = exact_dot
    functor = exact
  []
  [g_grad]
    type = FunctorElementalGradientAux
    variable = g_grad
    functor = g
  []
  [exact_grad]
    type = FunctorElementalGradientAux
    variable = exact_grad
    functor = exact
  []

  # Samplers do not accept vector variables, so copy out the components after the gradients
  [g_grad_x]
    type = VectorVariableComponentAux
    variable = g_grad_x
    vector_variable = g_grad
    component = x
    execution_order_group = 1
  []
  [g_grad_y]
    type = VectorVariableComponentAux
    variable = g_grad_y
    vector_variable = g_grad
    component = y
    execution_order_group = 1
  []
  [g_grad_z]
    type = VectorVariableComponentAux
    variable = g_grad_z
    vector_variable = g_grad
    component = z
    execution_order_group = 1
  []
  [exact_grad_x]
    type = VectorVariableComponentAux
    variable = exact_grad_x
    vector_variable = exact_grad
    component = x
    execution_order_group = 1
  []
  [exact_grad_y]
    type = VectorVariableComponentAux
    variable = exact_grad_y
    vector_variable = exact_grad
    component = y
    execution_order_group = 1
  []
  [exact_grad_z]
    type = VectorVariableComponentAux
    variable = exact_grad_z
    vector_variable = exact_grad
    component = z
    execution_order_group = 1
  []

  # Largest relative difference over the value, time derivative, and gradient components
  [diff]
    type = ParsedAux
    variable = diff
    coupled_variables = 'g_value exact_value g_dot exact_dot g_grad_x exact_grad_x g_grad_y '
                        'exact_grad_y g_grad_z exact_grad_z'
    expression = 'd_value := abs((g_value - exact_value) / exact_value);
                  d_dot := abs((g_dot - exact_dot) / exact_dot);
                  d_x := abs((g_grad_x - exact_grad_x) / exact_grad_x);
                  d_y := abs((g_grad_y - exact_grad_y) / exact_grad_y);
                  d_z := abs((g_grad_z - exact_grad_z) / exact_grad_z);
                  max(max(max(d_value, d_dot), max(d_x, d_y)), d_z)'
    execution_order_group = 2
  []
[]

[Postprocessors]
  [diff]
    type = ElementExtremeValue
    variable = diff
    value_type = max
    outputs = none
  []
  [max_diff]
    type = TimeExtremeValue
    postprocessor = diff
    value_type = abs_max
  []
[]

[Executioner]
  type = Transient
  start_time = 0.8
  dt = 0.1
  num_steps = 1
[]

[Outputs]
  csv = true
[]
