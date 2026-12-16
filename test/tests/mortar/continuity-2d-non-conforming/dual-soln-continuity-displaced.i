# The dual Lagrange multiplier continuity case on the displaced second-order mesh, with a first-order
# multiplier, and the mortar segment geometry derivatives in the Jacobian. No other variable is first
# order, so only the multiplier needs the first-order standard shape functions that the dual ones
# are formed from.
!include dual-soln-continuity.i

[Mesh]
  second_order := true
  displacements = 'disp_x disp_y'
[]

[Variables]
  [T]
    order := SECOND
  []
  [disp_x]
    block = '1 2'
    order = SECOND
  []
  [disp_y]
    block = '1 2'
    order = SECOND
  []
[]

[Kernels]
  [disp_x]
    type = Diffusion
    variable = disp_x
    block = '1 2'
  []
  [disp_y]
    type = Diffusion
    variable = disp_y
    block = '1 2'
  []
[]

# The multiplier must vary along the interface: the dual shape functions sum to one, so the
# geometry derivatives of a uniform multiplier vanish
[ICs]
  [T]
    type = FunctionIC
    variable = T
    function = '1 + x + 2 * y + x * y'
  []
  [lambda]
    type = FunctionIC
    variable = lambda
    function = '1 + 3 * y'
  []
  [disp_x]
    type = FunctionIC
    variable = disp_x
    function = '0.002 * sin(5 * y + 1)'
  []
  [disp_y]
    type = FunctionIC
    variable = disp_y
    function = '0.03 * cos(4 * x + 3 * y)'
  []
[]

[Constraints]
  [mortar]
    use_displaced_mesh = true
    segment_geometry_derivatives = true
  []
[]
